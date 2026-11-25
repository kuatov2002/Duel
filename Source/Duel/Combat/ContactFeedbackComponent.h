#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ContactFeedbackComponent.generated.h"

struct FDeflectEvent;

/**
 * Everything a contact looks, sounds and feels like, driven by one event.
 *
 * UCombatComponent decides what a blow was and hands the same FDeflectEvent to both fighters in
 * the same frame. This component, one on each fighter, turns it into feedback:
 *  - the struck fighter's copy presents the contact to the world, once: sparks where the blades
 *    met, the light, the sound, the camera shake, the pad rumble;
 *  - the attacker's copy plays the attacker's "thrown back" action from its own pack when the
 *    last blow of a series is deflected, or any blow is deflected by rule (REFERENCE_SPEC, C).
 * Nothing else in the game spawns hit feedback.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API UContactFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

private:
	void HandleContact(const FDeflectEvent& Event);
	void Present(const FDeflectEvent& Event, const FVector& Location, float Gap);
	void React(const FDeflectEvent& Event);
};
