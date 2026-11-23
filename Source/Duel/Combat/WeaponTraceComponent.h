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
 * A fast swing lasts 50 ms: at 30 fps that is a frame and a half, and no interpolation between
 * two rendered poses can recover the arc. So the blade is not read from the rendered pose at
 * all. Each hit window is cut into a fixed grid of montage times, and for every grid point the
 * weapon bone is evaluated straight from the animation. The grid is the same at any frame
 * rate; a frame simply processes however many grid points the montage crossed during it.
 *
 * What this gives:
 *  - the same blade path, and so the same hits, at 30, 60 and 144 fps;
 *  - a hit window exactly as long as its ANS_HitWindow, read from montage positions rather
 *    than from notify callbacks (which arrive a frame or two late);
 *  - the contact time inside the frame, which is what deflect timing is measured against.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API UWeaponTraceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeaponTraceComponent();

	/** Reads the ANS_HitWindow ranges of the montage about to play. */
	void BeginAction(const UAnimMontage* Montage);

	void SetMesh(USkeletalMeshComponent* InMesh);

	/** Bone the blade is attached to. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FName SocketName = TEXT("hand_r");

	/** Blade start (Base) in the bone's space, cm. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FVector BladeBase = FVector::ZeroVector;

	/** Blade end (Tip) in the bone's space, cm. Mid is halfway. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FVector BladeTip = FVector(0.f, 0.f, 90.f);

	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = 1, Units = "cm"))
	float Radius = 12.f;

	/** Spacing of the sampling grid, in montage seconds. Small enough that the tip moves less than one radius per step. */
	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = 0.001, Units = "s"))
	float SampleInterval = 0.004f;

	/** Grid points swept so far in the current action. For tests and the debug view. */
	int32 GetNumSamplesTraced() const { return NumSamplesTraced; }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FHitWindow
	{
		float Start; // montage time
		float Step;  // grid spacing: the window is divided evenly
		int32 NumSteps;
		/** Next grid point to process; 0 means the window has not been entered. */
		int32 NextSample;
		/** World positions of Base, Mid, Tip at the last processed grid point. */
		FVector LastPoints[3];
	};

	/** The weapon bone in component space at a montage time, straight from the animation. */
	bool EvaluateWeaponBone(const UAnimMontage* Montage, float MontageTime, FTransform& OutComponentSpace) const;
	void SweepSegment(const FVector From[3], const FVector To[3], double HitTime);
	bool TryHit(AActor* Target, double HitTime);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Mesh;

	TArray<FHitWindow> HitWindows;
	TWeakObjectPtr<const UAnimMontage> WindowMontage;

	bool bHasPrevious = false;
	FTransform PreviousComponentToWorld;
	TWeakObjectPtr<const UAnimMontage> PreviousMontage;
	float PreviousPosition = 0.f;

	/** One swing, one hit per target. */
	TSet<TWeakObjectPtr<AActor>> HitThisSwing;
	int32 NumSamplesTraced = 0;
};
