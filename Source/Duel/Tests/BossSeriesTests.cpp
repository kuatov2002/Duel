#include "Tests/CombatTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetRegistryModule.h"
#include "Combat/ActionData.h"
#include "Combat/CombatNotifies.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Game/DuelSettings.h"

namespace
{
	constexpr EAutomationTestFlags SeriesTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	// CombatDesign, "Отмены и hitstop: бюджет реакции": after the hitstop of one blow and the
	// earliest moment a guard press counts again, the player is owed this long to react.
	constexpr float ReactionBudget = 0.25f;
	// Upper bound the design allows from the end of a deflect's or guard's hitstop to the next deflect.
	constexpr float DeflectToDeflect = 0.1f;
}

/**
 * The series rule: between two blows of one boss attack there is always time to answer the
 * second, whatever the first did to the player. Checked on every attack of every fighter's data.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBossSeriesRuleTest, "Duel.Boss.SeriesLeavesTimeToAnswer", SeriesTestFlags)
bool FBossSeriesRuleTest::RunTest(const FString& Parameters)
{
	const UCombatantData* Player = UDuelSettings::Get().PlayerData.LoadSynchronous();
	if (!TestNotNull(TEXT("player data"), Player) || !TestNotNull(TEXT("the player's flinch"), Player->FlinchAction.Get()))
	{
		return false;
	}

	// A blow that lands leaves the player in a flinch: the wait is until the flinch lets guard through.
	float FlinchToGuard = -1.f;
	const UActionData* Flinch = Player->FlinchAction;
	for (const FAnimNotifyEvent& Event : Flinch->Montage ? Flinch->Montage->Notifies : TArray<FAnimNotifyEvent>())
	{
		const UANS_CancelWindow* Cancel = Cast<UANS_CancelWindow>(Event.NotifyStateClass);
		if (Cancel && Cancel->CancelInto == DuelTags::Window_Cancel_Guard)
		{
			FlinchToGuard = (Event.GetTriggerTime() - Flinch->MontageStartTime) / Flinch->PlayRate;
		}
	}
	if (!TestTrue(TEXT("the flinch has a guard cancel window"), FlinchToGuard >= 0.f))
	{
		return false;
	}

	float Needed = 0.f;
	for (const TPair<EHitOutcome, FOutcomeFeedback>& Row : Player->Feedback)
	{
		const float Wait = Row.Key == EHitOutcome::Hit ? FlinchToGuard : DeflectToDeflect;
		Needed = FMath::Max(Needed, Row.Value.Hitstop + Wait + ReactionBudget);
	}

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/Duel/Data") });
	TArray<FAssetData> Assets;
	Registry.GetAssetsByPath(TEXT("/Game/Duel/Data"), Assets, true);

	int32 NumSeries = 0;
	for (const FAssetData& Asset : Assets)
	{
		const UCombatantData* Data = Cast<UCombatantData>(Asset.GetAsset());
		for (const UActionData* Attack : Data ? Data->AttackSet : TArray<TObjectPtr<UActionData>>())
		{
			TArray<FVector2f> Windows;
			if (Attack)
			{
				Attack->GetHitWindows(Windows);
			}
			TestTrue(FString::Printf(TEXT("%s of %s has a damage window"), *GetNameSafe(Attack), *Data->GetName()), Windows.Num() > 0);
			for (int32 Index = 1; Index < Windows.Num(); ++Index)
			{
				// Worst case: the first blow lands as its window closes, the next as its window opens.
				const float Interval = Windows[Index].X - Windows[Index - 1].Y;
				++NumSeries;
				TestTrue(FString::Printf(TEXT("%s of %s, blow %d to %d: %.0f ms between contacts, %.0f ms needed"),
					*Attack->GetName(), *Data->GetName(), Index, Index + 1, Interval * 1000.f, Needed * 1000.f), Interval >= Needed);
			}
		}
	}
	TestTrue(TEXT("at least one series was checked"), NumSeries > 0);
	return true;
}

#endif
