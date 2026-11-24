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
 *  - each copy moves its own body through UDuelReactionComponent: the attacker's weapon is
 *    knocked back on every deflect, and the attacker is thrown back when the last blow of a
 *    series is deflected (REFERENCE_SPEC, B and C).
 * Nothing else in the game spawns hit feedback.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API UContactFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Where the sparks go: between the two blades if both are known, else the reported contact point. OutGap is the distance between the blades there. */
	FVector FindSparkPoint(const FDeflectEvent& Event, float& OutGap) const;

protected:
	virtual void BeginPlay() override;

private:
	void HandleContact(const FDeflectEvent& Event);
	void Present(const FDeflectEvent& Event);
	void React(const FDeflectEvent& Event);

	/** Which way the next flick of a deflecting boss goes. */
	float NextFlickSide = 1.f;
};
