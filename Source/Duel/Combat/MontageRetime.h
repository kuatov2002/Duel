#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MontageRetime.generated.h"

class UAnimMontage;
class UAnimSequence;

/**
 * Editor tooling for Scripts/Editor/BuildPlayerActions.py: fits a clip to the design's timings
 * by cutting it into pieces that each play at their own rate (wind-up, strike, recovery).
 *
 * The rates are baked into the montage, so montage time is real time: a window drawn at
 * 0.183 s opens 0.183 s after the action starts at any frame rate, and nothing has to switch
 * play rates while the game runs.
 */
UCLASS()
class DUEL_API UMontageRetime : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Knots are (real seconds, clip seconds), ascending. The montage becomes one piece of the
	 * clip per pair of neighbouring knots. With bAppend the pieces are added after what the
	 * montage already holds (the knots' real times continue from there), which is how an attack
	 * is joined to its separate recovery clip. Editor only.
	 */
	UFUNCTION(BlueprintCallable, Category = "Duel|Editor")
	static void SetPieces(UAnimMontage* Montage, UAnimSequence* Clip, const TArray<FVector2D>& Knots, bool bAppend = false);
};
