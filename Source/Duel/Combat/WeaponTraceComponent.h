#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponTraceComponent.generated.h"

class UAnimMontage;
class USkeletalMeshComponent;

/** Trace channel for weapons. Declared in Config/DefaultEngine.ini; hurtboxes block it. */
#define ECC_Weapon ECC_GameTraceChannel1

/**
 * Melee hit detection that does not depend on the frame rate.
 *
 * Each frame the blade moves from last frame's pose to this frame's. The component sweeps
 * spheres along that motion, and:
 *  - splits a fast frame into substeps, interpolating the whole weapon transform (rotation
 *    included) so the sweep follows the arc instead of cutting the corner;
 *  - clips the first and last frame of a hit window to the window's exact montage times, so a
 *    window is the same length at 30 and at 144 fps;
 *  - reports the contact time inside the frame, which is what deflect timing is measured against.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API UWeaponTraceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeaponTraceComponent();

	/** Called by ANS_HitWindow with the window's range in montage time. */
	void BeginWindow(const UAnimMontage* Montage, float StartPosition, float EndPosition);

	void SetMesh(USkeletalMeshComponent* InMesh);

	/** Socket or bone the blade is attached to. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FName SocketName = TEXT("hand_r");

	/** Blade start (Base) in socket space, cm. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FVector BladeBase = FVector::ZeroVector;

	/** Blade end (Tip) in socket space, cm. Mid is halfway. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FVector BladeTip = FVector(0.f, 0.f, 90.f);

	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = 1, Units = "cm"))
	float Radius = 12.f;

	/** Upper bound on substeps per frame, so a teleport cannot cost thousands of sweeps. */
	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = 1))
	int32 MaxSubsteps = 24;

	bool IsWindowActive() const { return bWindowActive; }
	/** Substeps used by the last traced frame. For tests and the debug view. */
	int32 GetLastSubstepCount() const { return LastSubstepCount; }

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Sweeps the part of this frame's motion between two fractions of the frame (0 = last pose, 1 = current). */
	void SweepFrame(const FTransform& Previous, const FTransform& Current, float FromFraction, float ToFraction);
	void TryHit(AActor* Target, double HitTime);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Mesh;

	bool bWindowActive = false;
	TWeakObjectPtr<const UAnimMontage> WindowMontage;
	float WindowStart = 0.f;
	float WindowEnd = 0.f;

	bool bHasPrevious = false;
	FTransform PreviousSocket;
	TWeakObjectPtr<const UAnimMontage> PreviousMontage;
	float PreviousPosition = 0.f;

	/** One swing, one hit per target. */
	TSet<TWeakObjectPtr<AActor>> HitThisSwing;
	int32 LastSubstepCount = 0;
};
