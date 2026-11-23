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
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_SuperArmor);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Flinching);

	// Windows opened by Anim Notify States on the current action's montage.
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_BufferOpen);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Combo);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Deflect);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_HitActive);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Cancel_Attack);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Cancel_Guard);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Cancel_Dodge);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Cancel_Jump);
	DUEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Window_Cancel_Heal);
}
