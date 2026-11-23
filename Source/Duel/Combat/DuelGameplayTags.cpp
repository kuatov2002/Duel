#include "Combat/DuelGameplayTags.h"

namespace DuelTags
{
	UE_DEFINE_GAMEPLAY_TAG(State_Guarding, "State.Guarding");
	UE_DEFINE_GAMEPLAY_TAG(State_Attacking, "State.Attacking");
	UE_DEFINE_GAMEPLAY_TAG(State_Invulnerable, "State.Invulnerable");
	UE_DEFINE_GAMEPLAY_TAG(State_PostureBroken, "State.PostureBroken");
	UE_DEFINE_GAMEPLAY_TAG(State_Dead, "State.Dead");
	UE_DEFINE_GAMEPLAY_TAG(State_Dodging, "State.Dodging");
	UE_DEFINE_GAMEPLAY_TAG(State_SuperArmor, "State.SuperArmor");
	UE_DEFINE_GAMEPLAY_TAG(State_Flinching, "State.Flinching");
	UE_DEFINE_GAMEPLAY_TAG(State_Healing, "State.Healing");

	UE_DEFINE_GAMEPLAY_TAG(Window_BufferOpen, "Input.BufferOpen");
	UE_DEFINE_GAMEPLAY_TAG(Window_Combo, "Window.Combo");
	UE_DEFINE_GAMEPLAY_TAG(Window_Deflect, "Window.Deflect");
	UE_DEFINE_GAMEPLAY_TAG(Window_HitActive, "Window.HitActive");
	UE_DEFINE_GAMEPLAY_TAG(Window_Cancel_Attack, "Window.Cancel.Attack");
	UE_DEFINE_GAMEPLAY_TAG(Window_Cancel_Guard, "Window.Cancel.Guard");
	UE_DEFINE_GAMEPLAY_TAG(Window_Cancel_Dodge, "Window.Cancel.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Window_Cancel_Jump, "Window.Cancel.Jump");
	UE_DEFINE_GAMEPLAY_TAG(Window_Cancel_Heal, "Window.Cancel.Heal");
}
