#include "Combat/WeaponTraceComponent.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

UWeaponTraceComponent::UWeaponTraceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After animation has produced this frame's pose, so the socket is where the blade is drawn.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UWeaponTraceComponent::SetMesh(USkeletalMeshComponent* InMesh)
{
	Mesh = InMesh;
	bHasPrevious = false;
}

void UWeaponTraceComponent::BeginWindow(const UAnimMontage* Montage, float StartPosition, float EndPosition)
{
	bWindowActive = Montage != nullptr && EndPosition > StartPosition;
	WindowMontage = Montage;
	WindowStart = StartPosition;
	WindowEnd = EndPosition;
	HitThisSwing.Reset();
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
	const FTransform Socket = Mesh->GetSocketTransform(SocketName);
	const float Position = Montage ? Anim->Montage_GetPosition(Montage) : 0.f;

	if (bWindowActive)
	{
		if (Montage != WindowMontage.Get())
		{
			// The attack was cancelled or finished.
			bWindowActive = false;
		}
		else if (bHasPrevious)
		{
			// The pose a frame ago belongs to this montage only if it was already playing then.
			const float From = PreviousMontage.Get() == Montage ? PreviousPosition : 0.f;
			const float Span = Position - From;
			if (Span > UE_SMALL_NUMBER)
			{
				// Portion of this frame that lies inside the hit window.
				const float FromFraction = FMath::Clamp((WindowStart - From) / Span, 0.f, 1.f);
				const float ToFraction = FMath::Clamp((WindowEnd - From) / Span, 0.f, 1.f);
				if (ToFraction > FromFraction)
				{
					SweepFrame(PreviousSocket, Socket, FromFraction, ToFraction);
				}
			}
			if (Position >= WindowEnd)
			{
				bWindowActive = false;
			}
		}
	}

	PreviousSocket = Socket;
	PreviousMontage = Montage;
	PreviousPosition = Position;
	bHasPrevious = true;
}

void UWeaponTraceComponent::SweepFrame(const FTransform& Previous, const FTransform& Current, float FromFraction, float ToFraction)
{
	UWorld* World = GetWorld();
	const FVector Points[] = { BladeBase, (BladeBase + BladeTip) * 0.5f, BladeTip };

	auto PoseAt = [&Previous, &Current](float Fraction)
	{
		FTransform Pose;
		Pose.Blend(Previous, Current, Fraction);
		return Pose;
	};
	const FTransform Start = PoseAt(FromFraction);
	const FTransform End = PoseAt(ToFraction);

	// Enough substeps that no blade point travels further than one sphere radius per step.
	float MaxTravel = 0.f;
	for (const FVector& Point : Points)
	{
		MaxTravel = FMath::Max(MaxTravel, FVector::Dist(Start.TransformPosition(Point), End.TransformPosition(Point)));
	}
	const int32 NumSteps = FMath::Clamp(FMath::CeilToInt(MaxTravel / Radius), 1, MaxSubsteps);
	LastSubstepCount = NumSteps;

	const double FrameSeconds = World->GetDeltaSeconds();
	const double FrameStartTime = World->GetTimeSeconds() - FrameSeconds;
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(Radius);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponTrace), false, GetOwner());
	const bool bDraw = DuelDebug::ShowHitboxes();

	for (int32 Step = 0; Step < NumSteps; ++Step)
	{
		const float StepFrom = FMath::Lerp(FromFraction, ToFraction, static_cast<float>(Step) / NumSteps);
		const float StepTo = FMath::Lerp(FromFraction, ToFraction, static_cast<float>(Step + 1) / NumSteps);
		const FTransform PoseFrom = PoseAt(StepFrom);
		const FTransform PoseTo = PoseAt(StepTo);
		const double HitTime = FrameStartTime + StepTo * FrameSeconds;

		for (const FVector& Point : Points)
		{
			const FVector A = PoseFrom.TransformPosition(Point);
			FVector B = PoseTo.TransformPosition(Point);
			if (A.Equals(B, 0.01))
			{
				// A zero-length sweep reports nothing; nudge it so a still blade can still touch.
				B += FVector(0.f, 0.f, 0.02f);
			}

			TArray<FHitResult> Hits;
			World->SweepMultiByChannel(Hits, A, B, FQuat::Identity, ECC_Weapon, Sphere, Params);
			for (const FHitResult& Hit : Hits)
			{
				TryHit(Hit.GetActor(), HitTime);
			}
			if (bDraw)
			{
				DrawDebugSphere(World, B, Radius, 8, FColor::Red, false, 0.5f);
			}
		}
	}
}

void UWeaponTraceComponent::TryHit(AActor* Target, double HitTime)
{
	UCombatComponent* TargetCombat = Target ? Target->FindComponentByClass<UCombatComponent>() : nullptr;
	const UCombatComponent* OwnerCombat = GetOwner()->FindComponentByClass<UCombatComponent>();
	const UActionData* Action = OwnerCombat ? OwnerCombat->GetCurrentAction() : nullptr;
	if (!TargetCombat || !Action || HitThisSwing.Contains(Target))
	{
		return;
	}

	// Section 13.5: no hits through walls. The blade tip may poke through thin geometry, so the
	// check runs from the attacker's body to the target, not from the blade.
	FHitResult Wall;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponLineOfSight), false, GetOwner());
	Params.AddIgnoredActor(Target);
	if (GetWorld()->LineTraceSingleByChannel(Wall, GetOwner()->GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Params))
	{
		return;
	}

	HitThisSwing.Add(Target);
	FAttackData Attack = Action->Hit;
	if (Attack.AttackId.IsNone())
	{
		Attack.AttackId = Action->GetFName();
	}
	Attack.Instigator = GetOwner();
	Attack.HitTime = HitTime;
	TargetCombat->ResolveIncomingHit(Attack);
}
