#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OutcomeFlash.generated.h"

class UPointLightComponent;

/**
 * The flash of light of a contact: a point light that fades in a fraction of a second. Colour
 * and size come from the outcome's feedback data. The sparks themselves are particles.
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
	TObjectPtr<UPointLightComponent> Light;

	float Radius = 0.f;
	float Age = 0.f;
};
