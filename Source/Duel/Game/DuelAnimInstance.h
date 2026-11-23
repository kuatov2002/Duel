#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DuelAnimInstance.generated.h"

/**
 * Native parent of the fighter Anim Blueprint. It computes everything the anim graph reads,
 * so the Blueprint holds only the graph itself: a strafing blend space, an in-air pose and
 * the montage slots. No Blueprint event graph logic.
 */
UCLASS()
class DUEL_API UDuelAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Horizontal speed, cm/s. */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float Speed = 0.f;

	/**
	 * Angle between where the body faces and where it moves, in degrees: 0 forward, 90 right,
	 * -90 left, 180 back. The body faces the camera or the lock-on target, so moving sideways
	 * or backwards is a strafe and needs its own clip (section 2.1).
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsInAir = false;
};
