#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LockOnComponent.generated.h"

/**
 * Lock-on (section 7): picks a target, keeps the owner's control rotation on it and lets go
 * when the target is dead, too far or out of sight for too long.
 *
 * Only the control rotation is driven here. The camera hangs on it through the spring arm and
 * the body turns to it through the movement component, so nothing else needs to know.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API ULockOnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULockOnComponent();

	/** Locks the best target, or lets go of the current one. */
	void Toggle();
	/** True if a target was found and locked. */
	bool TryLock();
	void Release();

	bool IsLocked() const { return Target.IsValid(); }
	AActor* GetTarget() const { return Target.Get(); }

	/**
	 * The fighter the player most likely means: alive, in range, in sight, scored by the angle
	 * to the centre of the screen and by distance. General on purpose, though there is one boss.
	 */
	AActor* FindBestTarget() const;

	/** The point the camera turns to: the middle of the target's body. */
	static FVector AimPoint(const AActor& Of);

	/** Added to the fixed pitch by the camera code: squeezed against a wall, or a big boss up close. */
	float PitchOffset = 0.f;

	UPROPERTY(EditAnywhere, Category = "Lock On", meta = (ClampMin = 0, Units = "cm"))
	float MaxDistance = 2500.f;

	/** The lock survives this long behind cover, so a pillar between the fighters does not drop it. */
	UPROPERTY(EditAnywhere, Category = "Lock On", meta = (ClampMin = 0, Units = "s"))
	float BreakWithoutSightSeconds = 1.f;

	/** RInterpTo speed of the control rotation; section 7 asks for 8 to 12. */
	UPROPERTY(EditAnywhere, Category = "Lock On", meta = (ClampMin = 0))
	float InterpSpeed = 10.f;

	/** Fixed camera pitch while locked; the player sits in the lower third of the frame. */
	UPROPERTY(EditAnywhere, Category = "Lock On", meta = (Units = "deg"))
	float Pitch = -11.f;

	/**
	 * The camera looks this far to the side of the line to the target, so it stands behind the
	 * player's right shoulder: the target is seen next to the player, not hidden behind the
	 * player's back, and the blades meet in the open (REFERENCE_SPEC, G: player left of centre).
	 */
	UPROPERTY(EditAnywhere, Category = "Lock On", meta = (Units = "deg"))
	float YawOffset = -20.f;

	/** One metre of distance costs as much as this many degrees off the centre of the screen. */
	UPROPERTY(EditAnywhere, Category = "Lock On", meta = (ClampMin = 0))
	float DegreesPerMetre = 2.f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool HasLineOfSight(const AActor& To) const;

	TWeakObjectPtr<AActor> Target;
	float SecondsWithoutSight = 0.f;
};
