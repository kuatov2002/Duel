#pragma once

#include "CoreMinimal.h"

/** Debug switches from section 13.7 of the design document. */
namespace DuelDebug
{
	DUEL_API bool ShowHitboxes();
	DUEL_API bool ShowWindows();
	DUEL_API bool GodMode();
	/** Attack id the boss must use next, or NAME_None. */
	DUEL_API FName BossAttackForce();
	DUEL_API float HitstopScale();
	DUEL_API float ShakeScale();
	DUEL_API float FlashScale();
}
