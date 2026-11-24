#include "Combat/WeaponTraceComponent.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatNotifies.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"

UWeaponTraceComponent::UWeaponTraceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After animation and movement, so the montage position and the body's place are this frame's.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UWeaponTraceComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>())
	{
		Combat->OnActionStarted.AddWeakLambda(this, [this](const UActionData* Action) { BeginAction(Action->Montage); });
	}
}

void UWeaponTraceComponent::SetMesh(USkeletalMeshComponent* InMesh)
{
	Mesh = InMesh;
	bHasPrevious = false;
}

void UWeaponTraceComponent::BeginAction(const UAnimMontage* Montage)
{
	HitWindows.Reset();
	WindowMontage = Montage;
	NumSamplesTraced = 0;
	if (!Montage)
	{
		return;
	}
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (Cast<UANS_HitWindow>(Event.NotifyStateClass))
		{
			const float Length = Event.GetEndTriggerTime() - Event.GetTriggerTime();
			// The grid divides the window evenly, so its last point is exactly the window's end.
			const int32 NumSteps = FMath::Max(1, FMath::CeilToInt(Length / SampleInterval));
			HitWindows.Add({ Event.GetTriggerTime(), Length / NumSteps, NumSteps, 0, {} });
		}
	}
	// In the order the blows come: the last one is the last blow of the series.
	HitWindows.Sort([](const FHitWindow& A, const FHitWindow& B) { return A.Start < B.Start; });
}

bool UWeaponTraceComponent::EvaluateSocket(const UAnimSequence& Sequence, const FAnimExtractContext& Context, FName SocketOrBone, FVector& OutPoint) const
{
	FName BoneName = SocketOrBone;
	FTransform Result = FTransform::Identity;
	if (const USkeletalMeshSocket* Socket = Mesh->GetSocketByName(SocketOrBone))
	{
		BoneName = Socket->BoneName;
		Result = Socket->GetSocketLocalTransform();
	}

	const FReferenceSkeleton& Bones = Sequence.GetSkeleton()->GetReferenceSkeleton();
	int32 BoneIndex = Bones.FindBoneIndex(BoneName);
	if (BoneIndex == INDEX_NONE)
	{
		return false;
	}

	// Walk from the socket's bone up to the root, composing local transforms into component space.
	for (; BoneIndex != INDEX_NONE; BoneIndex = Bones.GetParentIndex(BoneIndex))
	{
		FTransform Local;
		if (BoneIndex == 0)
		{
			// Root motion is taken out of the pose and applied to the capsule, so in component
			// space the root stays where the reference pose puts it.
			Local = Bones.GetRefBonePose()[0];
		}
		else
		{
			Sequence.GetBoneTransform(Local, FSkeletonPoseBoneIndex(BoneIndex), Context, false);
		}
		Result = Result * Local;
	}
	OutPoint = Result.GetLocation();
	return true;
}

bool UWeaponTraceComponent::EvaluateSocketFromMontage(const UAnimMontage* Montage, float MontageTime, FName SocketOrBone, FVector& OutPoint) const
{
	if (!Mesh || !Montage || Montage->SlotAnimTracks.Num() == 0)
	{
		return false;
	}
	const FAnimSegment* Segment = Montage->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(MontageTime);
	const UAnimSequence* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
	if (!Sequence || !Sequence->GetSkeleton())
	{
		return false;
	}
	const FAnimExtractContext Context(static_cast<double>(Segment->ConvertTrackPosToAnimPos(MontageTime)));
	return EvaluateSocket(*Sequence, Context, SocketOrBone, OutPoint);
}

bool UWeaponTraceComponent::EvaluateBlade(const UAnimMontage* Montage, float MontageTime, FVector OutPoints[3]) const
{
	if (Montage->SlotAnimTracks.Num() == 0)
	{
		return false;
	}
	const FAnimSegment* Segment = Montage->SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(MontageTime);
	const UAnimSequence* Sequence = Segment ? Cast<UAnimSequence>(Segment->GetAnimReference()) : nullptr;
	if (!Sequence || !Sequence->GetSkeleton())
	{
		return false;
	}
	const FAnimExtractContext Context(static_cast<double>(Segment->ConvertTrackPosToAnimPos(MontageTime)));
	return EvaluateSocket(*Sequence, Context, BaseSocket, OutPoints[0])
		&& EvaluateSocket(*Sequence, Context, MidSocket, OutPoints[1])
		&& EvaluateSocket(*Sequence, Context, TipSocket, OutPoints[2]);
}

void UWeaponTraceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Mesh)
	{
		return;
	}
	const UAnimInstance* Anim = Mesh->GetAnimInstance();
	const UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	const float Position = Montage ? Anim->Montage_GetPosition(Montage) : 0.f;
	const FTransform ComponentToWorld = Mesh->GetComponentTransform();

	// This frame moved the montage from PreviousPosition to Position. That needs the montage
	// to have been playing a frame ago; on its very first frame there is no motion to sweep.
	const float Span = Position - PreviousPosition;
	if (bHasPrevious && Montage && Montage == WindowMontage.Get() && PreviousMontage.Get() == Montage && Span > UE_SMALL_NUMBER)
	{
		const UWorld* World = GetWorld();
		const double FrameSeconds = World->GetDeltaSeconds();
		const double FrameStartTime = World->GetTimeSeconds() - FrameSeconds;

		for (FHitWindow& Window : HitWindows)
		{
			// Process every grid point the montage has reached. Which frame a point falls into
			// depends on the frame rate; the points themselves do not.
			while (Window.NextSample <= Window.NumSteps)
			{
				const float SampleTime = Window.Start + Window.NextSample * Window.Step;
				if (SampleTime > Position)
				{
					break;
				}
				FVector Blade[3];
				if (!EvaluateBlade(Montage, SampleTime, Blade))
				{
					// No animation data to sample: fall back to the rendered pose at the end of the frame.
					Blade[0] = Mesh->GetSocketTransform(BaseSocket, RTS_Component).GetLocation();
					Blade[1] = Mesh->GetSocketTransform(MidSocket, RTS_Component).GetLocation();
					Blade[2] = Mesh->GetSocketTransform(TipSocket, RTS_Component).GetLocation();
				}

				// Where inside this frame the montage was at the sample. The body may have moved
				// during the frame, so its transform is interpolated to that moment.
				// Slerp rather than FTransform::Blend, which lerps raw quaternions and misbehaves
				// when two frames of the same rotation have opposite quaternion signs.
				const float Fraction = FMath::Clamp((SampleTime - PreviousPosition) / Span, 0.f, 1.f);
				const FTransform Body(
					FQuat::Slerp(PreviousComponentToWorld.GetRotation(), ComponentToWorld.GetRotation(), Fraction),
					FMath::Lerp(PreviousComponentToWorld.GetLocation(), ComponentToWorld.GetLocation(), Fraction),
					ComponentToWorld.GetScale3D());

				FVector Points[3];
				for (int32 Index = 0; Index < 3; ++Index)
				{
					Points[Index] = Body.TransformPosition(Blade[Index]);
				}

				if (Window.NextSample == 0)
				{
					// First point of a new swing: nothing to sweep from yet.
					HitThisSwing.Reset();
				}
				else
				{
					bSweepingLastWindow = &Window == &HitWindows.Last();
					SweepSeconds = Window.Step / FMath::Max(Anim->Montage_GetPlayRate(Montage), 0.01f);
					SweepMontageTime = SampleTime;
					SweepSegment(Window.LastPoints, Points, FrameStartTime + Fraction * FrameSeconds);
					++NumSamplesTraced;
					if (WindowMontage.Get() != Montage)
					{
						// The hit threw this fighter into another action (its blow was deflected and
						// it is thrown back): the windows being walked here are gone.
						bHasPrevious = false;
						return;
					}
				}
				for (int32 Index = 0; Index < 3; ++Index)
				{
					Window.LastPoints[Index] = Points[Index];
				}
				++Window.NextSample;
			}
		}
	}

	PreviousComponentToWorld = ComponentToWorld;
	PreviousMontage = Montage;
	PreviousPosition = Position;
	bHasPrevious = true;
}

void UWeaponTraceComponent::SweepSegment(const FVector From[3], const FVector To[3], double HitTime)
{
	for (int32 Index = 0; Index < 3; ++Index)
	{
		SweepFrom[Index] = From[Index];
		SweepTo[Index] = To[Index];
	}
	UWorld* World = GetWorld();
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(Radius);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponTrace), false, GetOwner());
	const bool bDraw = DuelDebug::ShowHitboxes();

	for (int32 Index = 0; Index < 3; ++Index)
	{
		FVector End = To[Index];
		if (From[Index].Equals(End, 0.01))
		{
			// A zero-length sweep reports nothing; nudge it so a still blade can still touch.
			End += FVector(0.f, 0.f, 0.02f);
		}
		TArray<FHitResult> Hits;
		World->SweepMultiByChannel(Hits, From[Index], End, FQuat::Identity, ECC_Weapon, Sphere, Params);
		for (const FHitResult& Hit : Hits)
		{
			TryHit(Hit, HitTime);
		}
		if (bDraw)
		{
			DrawDebugSphere(World, End, Radius, 8, FColor::Red, false, 0.5f);
		}
	}
}

bool UWeaponTraceComponent::TryHit(const FHitResult& Hit, double HitTime)
{
	AActor* Target = Hit.GetActor();
	UCombatComponent* TargetCombat = Target ? Target->FindComponentByClass<UCombatComponent>() : nullptr;
	const UCombatComponent* OwnerCombat = GetOwner()->FindComponentByClass<UCombatComponent>();
	const UActionData* Action = OwnerCombat ? OwnerCombat->GetCurrentAction() : nullptr;
	if (!TargetCombat || !Action || HitThisSwing.Contains(Target))
	{
		return false;
	}

	// Section 13.5: no hits through walls. The blade tip may poke through thin geometry, so the
	// check runs from the attacker's body to the target, not from the blade.
	FHitResult Wall;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponLineOfSight), false, GetOwner());
	Params.AddIgnoredActor(Target);
	// Aimed at the middle of the hurtbox that was touched. An actor's origin is often at its
	// feet, exactly on the floor, where the ray would report the floor as a wall.
	const FVector TargetPoint = Hit.GetComponent() ? Hit.GetComponent()->Bounds.Origin : Target->GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(Wall, GetOwner()->GetActorLocation(), TargetPoint, ECC_Visibility, Params))
	{
		return false;
	}

	HitThisSwing.Add(Target);
	FAttackData Attack = Action->Hit;
	if (Attack.AttackId.IsNone())
	{
		Attack.AttackId = Action->GetFName();
	}
	Attack.Instigator = GetOwner();
	Attack.HitTime = HitTime;
	Attack.BladeBase = SweepTo[0];
	Attack.BladeTip = SweepTo[2];
	Attack.TipVelocity = (SweepTo[2] - SweepFrom[2]) / SweepSeconds;
	Attack.bLastOfSeries = bSweepingLastWindow;
	Attack.MontageTime = SweepMontageTime;
	// A sweep that starts inside the hurtbox has no impact point; the sphere's own place is close enough.
	Attack.ContactPoint = Hit.bStartPenetrating ? Hit.TraceStart : Hit.ImpactPoint;
	TargetCombat->ResolveIncomingHit(Attack);
	return true;
}
