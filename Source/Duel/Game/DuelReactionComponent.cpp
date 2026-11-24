#include "Game/DuelReactionComponent.h"
#include "Animation/AnimInstance.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

void FAngularSpring::Kick(const FVector& Axis, float PeakDegrees, float PeakSeconds)
{
	// A critically damped spring given a velocity v swings out to v / (w * e) at time 1 / w.
	// Solved for v, with w chosen so that the peak falls at PeakSeconds.
	const float Omega = 1.f / FMath::Max(PeakSeconds, 0.01f);
	Velocity += Axis.GetSafeNormal() * (PeakDegrees * Omega * UE_EULERS_NUMBER);
}

void FAngularSpring::Step(float DeltaTime, float PeakSeconds, float DampingRatio)
{
	const float Omega = 1.f / FMath::Max(PeakSeconds, 0.01f);
	Velocity += (-Omega * Omega * Angle - 2.f * DampingRatio * Omega * Velocity) * DeltaTime;
	Angle += Velocity * DeltaTime;
}

UDuelReactionComponent::UDuelReactionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

FVector UDuelReactionComponent::AxisToMoveTip(const FVector& WorldDirection) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
	if (!Character || !Combat || Combat->GetData().ReactionBones.Num() == 0)
	{
		return FVector::ZeroVector;
	}
	// The arm turns about its first bone; the tip is what should move. A small turn about an
	// axis moves the tip by (axis x arm), so the axis that moves it along D is (arm x D).
	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	const FVector Arm = Mesh->GetSocketLocation(Combat->GetData().WeaponTipSocket) - Mesh->GetBoneLocation(Combat->GetData().ReactionBones[0].Bone);
	const FVector Axis = FVector::CrossProduct(Arm, WorldDirection);
	return GetOwner()->GetActorTransform().InverseTransformVectorNoScale(Axis).GetSafeNormal();
}

void UDuelReactionComponent::AddFlick(float Side, float Strength)
{
	const FVector Up = GetOwner()->GetActorUpVector();
	const FVector Right = GetOwner()->GetActorRightVector();
	const FVector Forward = GetOwner()->GetActorForwardVector();
	// Up and out to the side, a little towards the opponent: the blade goes to meet the blow.
	Flick.Kick(AxisToMoveTip(Up * 0.7f + Right * 0.6f * Side + Forward * 0.4f), FlickDegrees * Strength, FlickPeakSeconds);
}

void UDuelReactionComponent::AddRecoil(const FVector& ImpulseDirWorld, float Strength)
{
	Recoil.Kick(AxisToMoveTip(ImpulseDirWorld.GetSafeNormal()), RecoilDegrees * Strength, RecoilPeakSeconds);
}

void UDuelReactionComponent::RedrawPose() const
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Update with no time passed, then evaluate now instead of with the rest of the frame.
		Character->GetMesh()->TickAnimation(0.f, false);
		Character->GetMesh()->RefreshBoneTransforms();
	}
}

void UDuelReactionComponent::HoldAtMontageTime(float MontageTime)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
	UAnimInstance* Anim = Character ? Character->GetMesh()->GetAnimInstance() : nullptr;
	const UActionData* Action = Combat ? Combat->GetCurrentAction() : nullptr;
	if (!Anim || !Action || MontageTime < 0.f || !Anim->Montage_IsPlaying(Action->Montage))
	{
		return;
	}
	Anim->Montage_SetPosition(Action->Montage, MontageTime);
	RedrawPose();
}

bool UDuelReactionComponent::GetBlade(FVector& OutBase, FVector& OutTip) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
	if (!Character || !Combat || !Character->GetMesh()->DoesSocketExist(Combat->GetData().WeaponTipSocket))
	{
		return false;
	}
	OutBase = Character->GetMesh()->GetSocketLocation(Combat->GetData().WeaponBaseSocket);
	OutTip = Character->GetMesh()->GetSocketLocation(Combat->GetData().WeaponTipSocket);
	return true;
}

bool UDuelReactionComponent::MeetBlade(const FVector& OtherBase, const FVector& OtherTip, FVector& OutPoint, float& OutGap)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
	FVector Base;
	FVector Tip;
	if (!Character || !Combat || Combat->GetData().BladeMeetBone.IsNone() || !GetBlade(Base, Tip))
	{
		return false;
	}
	// Measured without the previous meet still on the arm.
	Meet = FAngularSpring();
	RedrawPose();
	GetBlade(Base, Tip);

	// A turn about the pivot keeps every point at its distance from the pivot. So a point of
	// this blade can be laid exactly on a point of the other blade only if both are equally far
	// from the pivot. Try points along the other blade, pair each with the point of this blade
	// at the same distance, and take the pair that needs the smallest turn.
	const FVector Pivot = Character->GetMesh()->GetBoneLocation(Combat->GetData().BladeMeetBone);
	constexpr int32 NumSteps = 16;
	float BestCost = TNumericLimits<float>::Max();
	FVector BestOwn = Base;
	FVector BestOther = OtherBase;
	for (int32 OtherStep = 2; OtherStep <= NumSteps; ++OtherStep) // not the hilt end of the other blade
	{
		const FVector Other = FMath::Lerp(OtherBase, OtherTip, static_cast<float>(OtherStep) / NumSteps);
		const float Distance = FVector::Dist(Other, Pivot);
		for (int32 OwnStep = 0; OwnStep <= NumSteps; ++OwnStep)
		{
			const FVector Own = FMath::Lerp(Base, Tip, static_cast<float>(OwnStep) / NumSteps);
			const float Mismatch = FMath::Abs(FVector::Dist(Own, Pivot) - Distance);
			const float Degrees = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct((Own - Pivot).GetSafeNormal(), (Other - Pivot).GetSafeNormal())));
			// A centimetre of leftover gap costs as much as two degrees of turning.
			const float Cost = Mismatch * 2.f + Degrees;
			if (Cost < BestCost)
			{
				BestCost = Cost;
				BestOwn = Own;
				BestOther = Other;
			}
		}
	}

	const FVector From = (BestOwn - Pivot).GetSafeNormal();
	const FVector To = (BestOther - Pivot).GetSafeNormal();
	const float Degrees = FMath::Min(FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(From, To))), MaxMeetDegrees);
	const FVector Axis = FVector::CrossProduct(From, To).GetSafeNormal();
	Meet.Angle = GetOwner()->GetActorTransform().InverseTransformVectorNoScale(Axis) * Degrees;
	RedrawPose();

	// What is on screen now, not what was asked for.
	GetBlade(Base, Tip);
	FVector OnOther;
	FVector OnOwn;
	FMath::SegmentDistToSegmentSafe(OtherBase, OtherTip, Base, Tip, OnOther, OnOwn);
	OutPoint = (OnOther + OnOwn) * 0.5f;
	OutGap = FVector::Dist(OnOther, OnOwn);
	return true;
}

void UDuelReactionComponent::PlayRepelled(float Duration)
{
	UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
	if (!Combat || Combat->IsDead() || Combat->IsPostureBroken())
	{
		return;
	}
	if (const UActionData* Repelled = Combat->GetData().RepelledAction)
	{
		Combat->StartAction(Repelled);
	}
	RepelDirection = -GetOwner()->GetActorForwardVector();
	RepelSeconds = FMath::Max(Duration, 0.05f);
	RepelElapsed = 0.f;
}

void UDuelReactionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Flick.Step(DeltaTime, FlickPeakSeconds, DampingRatio);
	Recoil.Step(DeltaTime, RecoilPeakSeconds, DampingRatio);
	Meet.Step(DeltaTime, MeetReturnSeconds, 1.f);

	if (RepelElapsed < RepelSeconds)
	{
		// Starts fast and eases to a stop: speed falls linearly to zero over the slide, which
		// covers exactly RepelDistance. Swept, so a wall stops it.
		const float Speed = 2.f * RepelDistance / RepelSeconds * (1.f - RepelElapsed / RepelSeconds);
		GetOwner()->AddActorWorldOffset(RepelDirection * Speed * DeltaTime, true);
		RepelElapsed += DeltaTime;
	}
}
