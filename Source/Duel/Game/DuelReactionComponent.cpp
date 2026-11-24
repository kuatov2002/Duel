#include "Game/DuelReactionComponent.h"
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

	if (RepelElapsed < RepelSeconds)
	{
		// Starts fast and eases to a stop: speed falls linearly to zero over the slide, which
		// covers exactly RepelDistance. Swept, so a wall stops it.
		const float Speed = 2.f * RepelDistance / RepelSeconds * (1.f - RepelElapsed / RepelSeconds);
		GetOwner()->AddActorWorldOffset(RepelDirection * Speed * DeltaTime, true);
		RepelElapsed += DeltaTime;
	}
}
