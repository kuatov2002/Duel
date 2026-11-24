#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponTraceComponent.generated.h"

class UAnimMontage;
class UAnimSequence;
class USkeletalMeshComponent;
struct FAnimExtractContext;

/** Trace channel for weapons. Declared in Config/DefaultEngine.ini; hurtboxes block it. */
#define ECC_Weapon ECC_GameTraceChannel1

/**
 * Melee hit detection that does not depend on the frame rate.
 *
 * A fast swing lasts 50 ms: at 30 fps that is a frame and a half, and no interpolation between
 * two rendered poses can recover the arc. So the blade is not read from the rendered pose at
 * all. Each hit window is cut into a fixed grid of montage times, and for every grid point the
 * three blade sockets (Base, Mid, Tip) are evaluated straight from the animation. The grid is
 * the same at any frame rate; a frame simply processes however many grid points the montage
 * crossed during it.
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

	/** Sockets (or bones) along the blade: where it starts above the guard, its middle, its point. */
	UPROPERTY(EditAnywhere, Category = "Weapon")
	FName BaseSocket = TEXT("WeaponBase");

	UPROPERTY(EditAnywhere, Category = "Weapon")
	FName MidSocket = TEXT("WeaponMid");

	UPROPERTY(EditAnywhere, Category = "Weapon")
	FName TipSocket = TEXT("WeaponTip");

	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = 1, Units = "cm"))
	float Radius = 12.f;

	/** Spacing of the sampling grid, in montage seconds. Small enough that the tip moves less than one radius per step. */
	UPROPERTY(EditAnywhere, Category = "Weapon", meta = (ClampMin = 0.001, Units = "s"))
	float SampleInterval = 0.004f;

	/**
	 * Where a socket or bone is in component space at a montage time, read from the clip and not
	 * from the rendered mesh. Tests compare this against the rendered socket: if they disagree,
	 * the montage is playing but the Anim Blueprint is not showing it.
	 */
	bool EvaluateSocketFromMontage(const UAnimMontage* Montage, float MontageTime, FName SocketOrBone, FVector& OutPoint) const;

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

	/** Base, Mid and Tip in component space at a montage time, straight from the animation. */
	bool EvaluateBlade(const UAnimMontage* Montage, float MontageTime, FVector OutPoints[3]) const;
	/** One socket or bone in component space, by walking the bone chain of the sequence. */
	bool EvaluateSocket(const UAnimSequence& Sequence, const FAnimExtractContext& Context, FName SocketOrBone, FVector& OutPoint) const;
	void SweepSegment(const FVector From[3], const FVector To[3], double HitTime);
	bool TryHit(const FHitResult& Hit, double HitTime);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Mesh;

	TArray<FHitWindow> HitWindows;
	TWeakObjectPtr<const UAnimMontage> WindowMontage;

	bool bHasPrevious = false;
	FTransform PreviousComponentToWorld;
	TWeakObjectPtr<const UAnimMontage> PreviousMontage;
	float PreviousPosition = 0.f;

	// The piece of the swing being swept right now. A hit carries it along, so the reaction
	// to a deflect knows where the blade was, how fast it moved and whether more blows follow.
	FVector SweepFrom[3];
	FVector SweepTo[3];
	float SweepSeconds = 1.f;
	float SweepMontageTime = -1.f;
	bool bSweepingLastWindow = false;

	/** One swing, one hit per target. */
	TSet<TWeakObjectPtr<AActor>> HitThisSwing;
	int32 NumSamplesTraced = 0;
};
