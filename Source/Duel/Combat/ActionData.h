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

	/** Play rate at the start. AN_SetMontagePlayRate notifies on the montage may change it later. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0.05))
	float PlayRate = 1.f;

	/** Montage time to start from, to skip a clip's long preamble. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0, Units = "s"))
	float MontageStartTime = 0.f;

	/** Scales the clip's root motion so the action covers the distance the design asks for. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (ClampMin = 0))
	float RootMotionScale = 1.f;

	/** State tag held for the whole action, e.g. State.Attacking. */
	UPROPERTY(EditAnywhere, Category = "Action", meta = (Categories = "State"))
	FGameplayTag StateTag;

	/** What a hit of this action does. Used only if the montage has an ANS_HitWindow. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	FAttackData Hit;

	/** Action an attack press chains into while this action's combo window is open. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	TObjectPtr<UActionData> ComboNext;
};
