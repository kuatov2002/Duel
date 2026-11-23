#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutcomeFlash.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Placeholder hit effect: a glowing ball with a light that shrinks out in a fraction of a
 * second. Colour and size come from the outcome's feedback data, so Perfect, Late, Guard and
 * Hit can be told apart at a glance. Replaced by Niagara sparks at the polish stage.
 */
UCLASS()
class DUEL_API AOutcomeFlash : public AActor
{
	GENERATED_BODY()

public:
	AOutcomeFlash();

	/** Radius is in cm; nothing is spawned for a radius of zero. */
	static void Spawn(UWorld* World, const FVector& Location, const FLinearColor& Color, float Radius);

	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Ball;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;

	float Radius = 0.f;
	float Age = 0.f;
};
