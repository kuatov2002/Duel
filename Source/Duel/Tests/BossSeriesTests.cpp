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

	/** When the blade reaches an opponent straight ahead: measured from the clip, or the damage window's opening. */
	float Arrival(const UActionData* Attack, const TArray<FVector2f>& Windows)
	{
		return Attack->ImpactTime > 0.f ? Attack->ImpactTime / Attack->PlayRate : Windows[0].X;
	}

	float MinWindup(const UActionData* Attack)
	{
		return Attack->Hit.bHeavy || Attack->Hit.PerilousType != EPerilousType::None ? 0.7f : 0.4f;
	}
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
			const bool bOpens = Data->AttackRules.ContainsByPredicate([Attack](const FBossAttackRule& Rule) { return Rule.Action == Attack; });
			if (Windows.Num() > 0 && bOpens)
			{
				// The task, section 3: a wind-up of at least 400 ms, 700 ms for heavy and perilous blows.
				// For an attack that begins a series; one that follows another answers to the links below.
				TestTrue(FString::Printf(TEXT("%s of %s: wind-up %.0f ms, at least %.0f"), *Attack->GetName(), *Data->GetName(), Arrival(Attack, Windows) * 1000.f, MinWindup(Attack) * 1000.f),
					Arrival(Attack, Windows) >= MinWindup(Attack));
			}
			if (Windows.Num() > 0 && Data->AttackRules.Num() > 0)
			{
				// And every blow has an answer: a perilous sweep is jumped or dodged, a thrust countered or deflected, the rest blocked or deflected.
				TestTrue(FString::Printf(TEXT("%s of %s has an answer"), *Attack->GetName(), *Data->GetName()),
					Attack->Hit.PerilousType != EPerilousType::None || Attack->Hit.bCanGuard || Attack->Hit.bCanDeflect);
			}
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
	// A series made of linked attacks (DECISIONS, D59): the same two rules across every link.
	for (const FAssetData& Asset : Assets)
	{
		const UCombatantData* Data = Cast<UCombatantData>(Asset.GetAsset());
		for (const FBossLink& Link : Data ? Data->Links : TArray<FBossLink>())
		{
			if (!TestNotNull(TEXT("a link's attacks"), Link.From.Get()) || !TestNotNull(TEXT("a link's attacks"), Link.To.Get()))
			{
				continue;
			}
			TArray<FVector2f> Before;
			TArray<FVector2f> After;
			Link.From->GetHitWindows(Before);
			Link.To->GetHitWindows(After);
			const FString Name = FString::Printf(TEXT("%s -> %s of %s"), *Link.From->GetName(), *Link.To->GetName(), *Data->GetName());
			if (After.Num() == 0)
			{
				// Into a lead-in (a hold): nothing lands, nothing to answer yet.
				continue;
			}
			++NumSeries;
			if (Before.Num() == 0)
			{
				// Out of a lead-in: the lead-in is the wind-up.
				const float Windup = Link.At + Arrival(Link.To, After);
				TestTrue(FString::Printf(TEXT("%s: wind-up %.0f ms, at least %.0f"), *Name, Windup * 1000.f, MinWindup(Link.To) * 1000.f), Windup >= MinWindup(Link.To));
				continue;
			}
			const float Interval = Link.At - Before.Last().Y + After[0].X;
			TestTrue(FString::Printf(TEXT("%s: %.0f ms between contacts, %.0f ms needed"), *Name, Interval * 1000.f, Needed * 1000.f), Interval >= Needed);
			if (Link.To->Hit.PerilousType != EPerilousType::None)
			{
				// The signal of a perilous blow comes as it starts: from there the player is owed the full wind-up.
				TestTrue(FString::Printf(TEXT("%s: perilous wind-up %.0f ms, at least %.0f"), *Name, Arrival(Link.To, After) * 1000.f, MinWindup(Link.To) * 1000.f),
					Arrival(Link.To, After) >= MinWindup(Link.To));
			}
		}
	}
	TestTrue(TEXT("at least one series was checked"), NumSeries > 0);
	return true;
}

#endif
