#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DuelAnimInstance.generated.h"

class UAnimationAsset;
class UCombatComponent;
struct FFighterAnimSet;
struct FAnimNode_BlendStack;

/** Which link of the pack's chains the base layer is on. */
UENUM()
enum class EDuelBaseState : uint8
{
	Idle,
	Start,
	Move,
	Stop,
	GuardStart,
	Guard,
	GuardEnd,
	GuardMoveStart,
	GuardMove,
	GuardMoveStop,
	JumpStart,
	Air,
	Land
};

/**
 * Native parent of the fighter Anim Blueprint. It walks the chains of the fighter's own pack
 * (FFighterAnimSet: start -> loop -> stop, guard start -> loop -> end, jump start -> loop -> land)
 * and hands the Blueprint one clip at a time. The Blueprint plays it through a Blend Stack node,
 * which cross-fades from whatever played before, and lays the action montages on top.
 *
 * Nothing is procedural: every pose on screen is a frame of a clip of the fighter's pack. The
 * clips carry root motion and the Anim Blueprint takes root motion from everything, so the
 * capsule moves exactly as far as the feet do (DECISIONS, D46).
 */
UCLASS()
class DUEL_API UDuelAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UDuelAnimInstance();

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** The clip (or blend space) of the base layer right now. Read by the Blend Stack node. */
	UPROPERTY(BlueprintReadOnly, Category = "Base")
	TObjectPtr<UAnimationAsset> BaseAsset;

	UPROPERTY(BlueprintReadOnly, Category = "Base")
	bool bBaseLoop = true;

	/** Cross-fade into BaseAsset when it changes. */
	UPROPERTY(BlueprintReadOnly, Category = "Base")
	float BaseBlendTime = 0.15f;

	UPROPERTY(BlueprintReadOnly, Category = "Base")
	float BasePlayRate = 1.f;

	/** X: direction of travel in degrees (0 ahead, 90 right), for the direction blend spaces. */
	UPROPERTY(BlueprintReadOnly, Category = "Base")
	FVector BaseBlendParameters = FVector::ZeroVector;

	/** Horizontal speed, cm/s. */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float Speed = 0.f;

	/** Angle between where the body faces and where it moves, in degrees: 0 forward, 90 right. */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsInAir = false;

	EDuelBaseState GetBaseState() const { return State; }

private:
	void Enter(EDuelBaseState NewState, UAnimationAsset* Asset, bool bLoop, float BlendTime, float PlayRate = 1.f, float StartTime = 0.f);
	/** Seconds left of the one-shot clip of the current state, at its play rate. */
	float OneShotLeft() const;
	void UpdateState(const FFighterAnimSet& Set, const UCombatComponent& Combat, float DeltaSeconds);
	/** The Blueprint's Blend Stack node, written directly: its inputs are this class's choice, not pins. */
	FAnimNode_BlendStack* FindBlendStack();

	FAnimNode_BlendStack* BlendStackNode = nullptr;

	EDuelBaseState State = EDuelBaseState::Idle;
	float StateTime = 0.f;
	/** Where in its clip the current state began. */
	float StartTime = 0.f;
	/** Direction the current start or loop moves in: the stop that follows is chosen from it. */
	float MoveDirection = 0.f;
	bool bFreeMove = false;
	bool bWasActing = false;
};
