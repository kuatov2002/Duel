#include "Game/LockOnComponent.h"
#include "Combat/CombatComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

ULockOnComponent::ULockOnComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

FVector ULockOnComponent::AimPoint(const AActor& Of)
{
	// Colliding components only: the visual part of a fighter may lean or swing far out.
	FVector Origin;
	FVector Extent;
	Of.GetActorBounds(true, Origin, Extent);
	return Origin;
}

bool ULockOnComponent::HasLineOfSight(const AActor& To) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LockOnSight), false, GetOwner());
	Params.AddIgnoredActor(&To);
	FHitResult Blocker;
	return !GetWorld()->LineTraceSingleByChannel(Blocker, GetOwner()->GetActorLocation(), AimPoint(To), ECC_Visibility, Params);
}

AActor* ULockOnComponent::FindBestTarget() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	// Where the screen looks, not where the body faces: the player chooses with the camera.
	const FVector View = (Pawn && Pawn->GetController()) ? Pawn->GetControlRotation().Vector().GetSafeNormal2D() : GetOwner()->GetActorForwardVector().GetSafeNormal2D();
	const FVector Origin = GetOwner()->GetActorLocation();

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UCombatComponent* Combat = *It != GetOwner() ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (!Combat || Combat->IsDead())
		{
			continue;
		}
		const FVector To = It->GetActorLocation() - Origin;
		const float Distance = To.Size2D();
		if (Distance > MaxDistance || !HasLineOfSight(**It))
		{
			continue;
		}
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(View, To.GetSafeNormal2D())));
		const float Score = Angle + Distance * 0.01f * DegreesPerMetre;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = *It;
		}
	}
	return Best;
}

bool ULockOnComponent::TryLock()
{
	Target = FindBestTarget();
	SecondsWithoutSight = 0.f;
	return Target.IsValid();
}

void ULockOnComponent::Release()
{
	Target.Reset();
	PitchOffset = 0.f;
}

void ULockOnComponent::Toggle()
{
	if (IsLocked())
	{
		Release();
	}
	else
	{
		TryLock();
	}
}

void ULockOnComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Locked = Target.Get();
	if (!Locked)
	{
		Target.Reset();
		return;
	}

	const UCombatComponent* Combat = Locked->FindComponentByClass<UCombatComponent>();
	const FVector To = AimPoint(*Locked) - GetOwner()->GetActorLocation();
	SecondsWithoutSight = HasLineOfSight(*Locked) ? 0.f : SecondsWithoutSight + DeltaTime;
	if ((Combat && Combat->IsDead()) || To.Size2D() > MaxDistance || SecondsWithoutSight > BreakWithoutSightSeconds)
	{
		Release();
		return;
	}

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (AController* Controller = Pawn ? Pawn->GetController() : nullptr)
	{
		const FRotator Wanted(Pitch + PitchOffset, To.Rotation().Yaw + YawOffset, 0.f);
		Controller->SetControlRotation(FMath::RInterpTo(Controller->GetControlRotation(), Wanted, DeltaTime, InterpSpeed));
	}
}
