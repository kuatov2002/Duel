#include "Combat/CombatNotifies.h"
#include "Combat/DuelGameplayTags.h"

FString UANS_CombatWindow::GetNotifyName_Implementation() const
{
	const FGameplayTag Tag = GetWindowTag();
	return Tag.IsValid() ? Tag.ToString() : Super::GetNotifyName_Implementation();
}

FGameplayTag UANS_BufferOpen::GetWindowTag() const { return DuelTags::Window_BufferOpen; }
FGameplayTag UANS_ComboWindow::GetWindowTag() const { return DuelTags::Window_Combo; }
FGameplayTag UANS_IFrames::GetWindowTag() const { return DuelTags::State_Invulnerable; }
FGameplayTag UANS_SuperArmor::GetWindowTag() const { return DuelTags::State_SuperArmor; }
FGameplayTag UANS_DeflectWindow::GetWindowTag() const { return DuelTags::Window_Deflect; }

FString UAN_SetMontagePlayRate::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("Play rate %.2f"), Rate);
}
