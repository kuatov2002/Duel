#include "Combat/CombatDebug.h"
#include "Combat/CombatantData.h"
#include "Duel.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

namespace
{
	TAutoConsoleVariable<int32> CVarShowHitboxes(TEXT("combat.ShowHitboxes"), 0, TEXT("Draw weapon traces and hurtboxes."), ECVF_Cheat);
	TAutoConsoleVariable<int32> CVarShowWindows(TEXT("combat.ShowWindows"), 0, TEXT("Draw vitals, the deflect window and the timeline of recent exchanges."), ECVF_Cheat);
	TAutoConsoleVariable<int32> CVarGodMode(TEXT("combat.GodMode"), 0, TEXT("The player takes no health damage. Hits still resolve."), ECVF_Cheat);
	TAutoConsoleVariable<FString> CVarBossAttackForce(TEXT("combat.BossAttackForce"), TEXT(""), TEXT("Attack id the boss must pick. Empty = normal selection."), ECVF_Cheat);
	TAutoConsoleVariable<float> CVarHitstopScale(TEXT("combat.HitstopScale"), 1.f, TEXT("Multiplier on every hitstop duration."), ECVF_Default);
	TAutoConsoleVariable<float> CVarShakeScale(TEXT("combat.ShakeScale"), 1.f, TEXT("Multiplier on every combat camera shake."), ECVF_Default);

	TAutoConsoleVariable<float> CVarFlashScale(TEXT("combat.FlashScale"), 1.f, TEXT("Multiplier on the size of outcome flashes. 0 turns them off."), ECVF_Default);

	// One command instead of a slider per parameter: sets any property of a loaded UCombatantData.
	FAutoConsoleCommand SetCommand(
		TEXT("combat.Set"),
		TEXT("combat.Set <AssetNameSubstring> <Property> <Value>. Example: combat.Set Player PerfectWindow 0.2"),
		FConsoleCommandWithArgsDelegate::CreateStatic([](const TArray<FString>& Args)
		{
			if (Args.Num() != 3)
			{
				UE_LOG(LogDuel, Display, TEXT("Usage: combat.Set <AssetNameSubstring> <Property> <Value>"));
				return;
			}
			int32 NumChanged = 0;
			for (TObjectIterator<UCombatantData> It; It; ++It)
			{
				if (It->HasAnyFlags(RF_ClassDefaultObject) || !It->GetName().Contains(Args[0]))
				{
					continue;
				}
				const FProperty* Property = It->GetClass()->FindPropertyByName(*Args[1]);
				if (Property && Property->ImportText_InContainer(*Args[2], *It, *It, PPF_None))
				{
					++NumChanged;
					UE_LOG(LogDuel, Display, TEXT("%s.%s = %s"), *It->GetName(), *Args[1], *Args[2]);
				}
			}
			if (NumChanged == 0)
			{
				UE_LOG(LogDuel, Display, TEXT("combat.Set: nothing matched '%s.%s'"), *Args[0], *Args[1]);
			}
		}));
}

namespace DuelDebug
{
	bool ShowHitboxes() { return CVarShowHitboxes.GetValueOnGameThread() != 0; }
	bool ShowWindows() { return CVarShowWindows.GetValueOnGameThread() != 0; }
	bool GodMode() { return CVarGodMode.GetValueOnGameThread() != 0; }
	FName BossAttackForce() { return FName(*CVarBossAttackForce.GetValueOnGameThread()); }
	float HitstopScale() { return CVarHitstopScale.GetValueOnGameThread(); }
	float ShakeScale() { return CVarShakeScale.GetValueOnGameThread(); }
	float FlashScale() { return CVarFlashScale.GetValueOnGameThread(); }
}
