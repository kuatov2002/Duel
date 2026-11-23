#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Combat/CombatTypes.h"
#include "ActionData.generated.h"

class UAnimMontage;

/**
 * One action a fighter can perform: an attack, a step, a heal. The montage carries every
 * timing window as Anim Notify States, so retiming an action never touches code:
 *   ANS_HitWindow, ANS_IFrames, ANS_BufferOpen, ANS_ComboWindow, ANS_CancelWindow, ...
 */
UCLASS(BlueprintType)
class DUEL_API UActionData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Action")
	TObjectPtr<UAnimMontage> Montage;

	/** Play rate of the whole montage. Attacks leave it at 1: their rates are baked into the montage piece by piece (UMontageRetime). */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0.05))
	float PlayRate = 1.f;

	/** Montage time to start from, to skip a clip's long preamble. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0, Units = "s"))
	float MontageStartTime = 0.f;

	/** Scales the clip's root motion so the action covers the distance the design asks for. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0))
	float RootMotionScale = 1.f;

	/** Montage time at which the action ends, to cut a clip's long return to idle. 0 = when the montage ends. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0, Units = "s"))
	float MontageEndTime = 0.f;

	/**
	 * Distance the action carries the fighter in its chosen direction, for clips with no root
	 * motion of their own. Covered at constant speed over TravelDuration.
	 */
	UPROPERTY(EditAnywhere, Category = "Action|Travel", meta = (ClampMin = 0, Units = "cm"))
	float TravelDistance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Action|Travel", meta = (ClampMin = 0.01, Units = "s"))
	float TravelDuration = 0.3f;

	/** True: travel where the stick points (steps). False: travel where the fighter faces (the lunge of an attack). */
	UPROPERTY(EditAnywhere, Category = "Action|Travel")
	bool bTravelAlongInput = false;

	/**
	 * Optional: four versions of this action for forward, back, left and right, in that order.
	 * The one matching the chosen direction is started instead of this action.
	 */
	UPROPERTY(EditAnywhere, Category = "Action|Travel")
	TArray<TObjectPtr<UActionData>> DirectionalVariants;

	/** State tag held for the whole action, e.g. State.Attacking. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (Categories = "State"))
	FGameplayTag StateTag;

	/** What a hit of this action does. Used only if the montage has an ANS_HitWindow. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	FAttackData Hit;

	/**
	 * Share of maximum health restored when the action runs to its end (section 2.9). An action
	 * that is knocked out of before the end restores nothing and keeps its charge.
	 */
	UPROPERTY(EditAnywhere, Category = "Heal", meta = (ClampMin = 0, ClampMax = 1))
	float HealFraction = 0.f;

	/** Action an attack press chains into while this action's combo window is open. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	TObjectPtr<UActionData> ComboNext;
};
