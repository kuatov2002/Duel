#pragma once

#include "NativeGameplayTags.h"

// Native tags so C++ never looks tags up by string at runtime.
namespace DuelTags
{
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Guarding);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_PostureBroken);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
}
