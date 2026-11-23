#include "Game/DuelAnimInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"

void UDuelAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const APawn* Pawn = TryGetPawnOwner();
	if (!Pawn)
	{
		return;
	}
	const FVector Velocity = Pawn->GetVelocity();
	Speed = Velocity.Size2D();

	// Below walking pace the direction of a tiny velocity is noise and would make the feet
	// flick between strafe clips; keep the last meaningful direction instead.
	if (Speed > 10.f)
	{
		const FVector Local = Pawn->GetActorTransform().InverseTransformVectorNoScale(Velocity);
		Direction = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	}

	const UPawnMovementComponent* Movement = Pawn->GetMovementComponent();
	bIsInAir = Movement && Movement->IsFalling();
}
