#pragma once

#include "CoreMinimal.h"
#include "Combat/CombatTypes.h"
#include "UObject/Interface.h"
#include "BossTelegraph.generated.h"

/** What a watching player can tell about a boss's attack: which one, when its blows land, how far along it is. */
struct FBossTelegraph
{
	/** Counts attacks started so far: tells one attack from the next. */
	int32 AttackSerial = 0;
	/** Seconds from the start of the attack at which each blow lands. Empty while no attack is on. */
	TArray<float, TInlineAllocator<4>> StrikeTimes;
	/** Index into StrikeTimes of the blow that comes next. */
	int32 NextStrike = 0;
	/** Seconds since the attack began, on the boss's own clock (it stands still in hitstop). */
	float Elapsed = 0.f;
	/** The boss is recovering from an attack: the player's turn. */
	bool bRecovering = false;
	/** The attack in progress is perilous: a sweep is jumped or dodged, a thrust is countered (CombatDesign 2.6). */
	EPerilousType Perilous = EPerilousType::None;
	/** The boss is guarding while it waits. */
	bool bGuarding = false;
};

UINTERFACE(MinimalAPI)
class UBossTelegraphSource : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by anything the bot can fight. The bot reads the opponent only through this, so
 * the greybox cube and the sword boss are the same opponent to it.
 */
class DUEL_API IBossTelegraphSource
{
	GENERATED_BODY()

public:
	virtual void GetTelegraph(FBossTelegraph& Out) const = 0;
};
