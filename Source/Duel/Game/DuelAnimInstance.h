#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "DuelAnimInstance.generated.h"

/**
 * Evaluates the anim graph, then adds the procedural reaction (flick, recoil) to a few bones.
 *
 * Why here and not as Modify Bone nodes in the graph: the rotation has to land after every
 * montage slot, on a list of bones that is data, and this way the whole of it is a dozen lines
 * of C++ next to the code that produces the rotation (DECISIONS, D34).
 */
USTRUCT()
struct FDuelAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FDuelAnimInstanceProxy() = default;
	explicit FDuelAnimInstanceProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	/** Copied from the game thread before every update: bone, and the share of the rotation it takes. */
	TArray<TPair<FName, float>> ReactionBones;
	/** Rotation vector in degrees, in component space. */
	FVector ReactionRotation = FVector::ZeroVector;
	/** The turn that lays blade on blade, and the one bone that takes all of it. */
	FVector MeetRotation = FVector::ZeroVector;
	FName MeetBone;

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;
};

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

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FDuelAnimInstanceProxy(this); }
};
