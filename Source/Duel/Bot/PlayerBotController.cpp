#include "Bot/PlayerBotController.h"
#include "Game/LockOnComponent.h"
#include "Combat/CombatComponent.h"
#include "Duel.h"
#include "Game/DuelInputConfig.h"
#include "Game/DuelSettings.h"
#include "Greybox/GreyboxBoss.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "InputActionValue.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	TAutoConsoleVariable<FString> CVarBotProfile(TEXT("bot.Profile"), TEXT(""),
		TEXT("Bot that plays instead of the human on the next map start: Perfect, Good, Spammer, Turtle. Empty = human."), ECVF_Default);

	constexpr float SpamInterval = 0.12f;
	constexpr float TapHoldTime = 0.1f;
	/** The bot walks in until it is this close, well inside the greybox strike range. */
	constexpr float EngageDistance = 200.f;
	/** Attack presses are sent while the boss is this close, one tap per interval. */
	constexpr float AttackDistance = 240.f;
	constexpr float AttackTapInterval = 0.2f;

	const FBotProfile* FindProfile(const FString& Name)
	{
		static const FBotProfile Profiles[] =
		{
			// Name, Style, ReactionTime, MotorNoise, IntervalNoise, AimLead, bAttacks
			{ TEXT("Perfect"), EBotStyle::Timed, 0.f, 0.f, 0.f, 0.075f, true },
			// Starting guess; to be replaced by the values Scripts/AnalyzeOffsets.py prints for a human session.
			{ TEXT("Good"), EBotStyle::Timed, 0.25f, 0.035f, 0.07f, 0.075f, true },
			{ TEXT("Spammer"), EBotStyle::Spammer, 0.f, 0.f, 0.f, 0.f },
			{ TEXT("Turtle"), EBotStyle::Turtle, 0.f, 0.f, 0.f, 0.f },
		};
		for (const FBotProfile& Candidate : Profiles)
		{
			if (Candidate.Name.ToString().Equals(Name, ESearchCase::IgnoreCase))
			{
				return &Candidate;
			}
		}
		return nullptr;
	}
}

bool APlayerBotController::GetRequestedProfile(FBotProfile& OutProfile)
{
	FString Name;
	if (!FParse::Value(FCommandLine::Get(), TEXT("Bot="), Name))
	{
		Name = CVarBotProfile.GetValueOnGameThread();
	}
	if (Name.IsEmpty())
	{
		return false;
	}
	const FBotProfile* Found = FindProfile(Name);
	if (!Found)
	{
		UE_LOG(LogDuel, Error, TEXT("Unknown bot profile '%s'."), *Name);
		return false;
	}
	OutProfile = *Found;
	return true;
}

void APlayerBotController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	GetRequestedProfile(Profile);
	Input = UDuelSettings::Get().InputConfig.LoadSynchronous();

	int32 Seed = 1;
	FParse::Value(FCommandLine::Get(), TEXT("BotSeed="), Seed);
	Random.Initialize(Seed);
	FParse::Value(FCommandLine::Get(), TEXT("BotSeconds="), RunSeconds);

	if (UCombatComponent* Combat = InPawn->FindComponentByClass<UCombatComponent>())
	{
		Combat->OnHitResolved.AddUObject(this, &APlayerBotController::HandleHitResolved);
		Combat->OnDied.AddWeakLambda(this, [this]() { ++NumDeaths; });
		Combat->OnPostureBroken.AddWeakLambda(this, [this]() { ++NumGuardBreaks; });
	}
	for (TActorIterator<AGreyboxBoss> It(GetWorld()); It; ++It)
	{
		It->GetCombat()->OnPostureBroken.AddWeakLambda(this, [this]() { ++NumBossBreaks; });
		It->GetCombat()->OnLifeLost.AddWeakLambda(this, [this]()
		{
			if (FirstPhaseSeconds < 0.0)
			{
				FirstPhaseSeconds = GetWorld()->GetTimeSeconds() - FightStartTime;
			}
		});
		It->GetCombat()->OnDied.AddWeakLambda(this, [this]()
		{
			++NumBossKills;
			if (FirstKillSeconds < 0.0)
			{
				FirstKillSeconds = GetWorld()->GetTimeSeconds() - FightStartTime;
			}
		});
		It->GetCombat()->OnReset.AddWeakLambda(this, [this]() { FightStartTime = GetWorld()->GetTimeSeconds(); });
	}
}

void APlayerBotController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WriteSummary();
	Super::EndPlay(EndPlayReason);
}

void APlayerBotController::Inject(const UInputAction* Action, const FVector2D& Value)
{
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		// An injection lasts one frame: holding means injecting every frame, releasing means stopping.
		Subsystem->InjectInputForAction(Action, FInputActionValue(Value), {}, {});
	}
}

float APlayerBotController::Gaussian()
{
	// Box-Muller. The lower bound keeps the logarithm finite.
	const float U = FMath::Max(Random.GetFraction(), 1.e-6f);
	const float V = Random.GetFraction();
	return FMath::Sqrt(-2.f * FMath::Loge(U)) * FMath::Cos(2.f * PI * V);
}

void APlayerBotController::PlayerTick(float DeltaTime)
{
	const APawn* BotPawn = GetPawn();
	AGreyboxBoss* Boss = nullptr;
	for (TActorIterator<AGreyboxBoss> It(GetWorld()); It; ++It)
	{
		Boss = *It;
		break;
	}

	if (BotPawn && Boss && Input)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		const FVector ToBoss = Boss->GetActorLocation() - BotPawn->GetActorLocation();

		// The bot fights locked on, like a player would, through the real lock-on.
		if (ULockOnComponent* LockOn = BotPawn->FindComponentByClass<ULockOnComponent>())
		{
			if (!LockOn->IsLocked() && LockOn->TryLock())
			{
				UE_LOG(LogDuel, Display, TEXT("Bot locked on %s."), *GetNameSafe(LockOn->GetTarget()));
			}
		}
		if (ToBoss.Size2D() > EngageDistance)
		{
			Inject(Input->MoveAction, FVector2D(0.f, 1.f));
		}

		switch (Profile.Style)
		{
		case EBotStyle::Timed:
			PerceivedTime += DeltaTime * BotPawn->CustomTimeDilation;
			TickTimed(*Boss, PerceivedTime);
			break;
		case EBotStyle::Spammer:
			// Down for the first half of every interval, up for the second.
			if (FMath::Fmod(Now, static_cast<double>(SpamInterval)) < SpamInterval * 0.5)
			{
				HoldGuardUntil = Now + KINDA_SMALL_NUMBER;
			}
			break;
		case EBotStyle::Turtle:
			HoldGuardUntil = Now + 1.0;
			break;
		}

		if (Now < HoldGuardUntil)
		{
			Inject(Input->GuardAction, FVector2D(1.f, 0.f));
		}

		// Its turn: the boss is recovering or open. One tap per interval; the game's own buffer
		// and combo window turn the taps into a combo, and a tap next to an open boss into a deathblow.
		const bool bBossOpen = Boss->GetCombat()->IsPostureBroken() || Boss->GetPhase() == EGreyboxPhase::Recovery;
		if (Profile.bAttacks && bBossOpen && !Boss->GetCombat()->IsDead() && ToBoss.Size2D() < AttackDistance
			&& FMath::Fmod(Now, static_cast<double>(AttackTapInterval)) < AttackTapInterval * 0.3)
		{
			Inject(Input->AttackAction, FVector2D(1.f, 0.f));
		}

		if (RunSeconds > 0.f && Now >= RunSeconds)
		{
			RunSeconds = 0.f;
			WriteSummary();
			FPlatformMisc::RequestExit(false);
		}
	}

	Super::PlayerTick(DeltaTime);
}

void APlayerBotController::TickTimed(const AGreyboxBoss& Boss, double Now)
{
	const FGreyboxAttack* Attack = Boss.GetCurrentAttack();
	const int32 Strike = Boss.GetNextStrikeIndex();
	if (!Attack)
	{
		// The attack ended or was interrupted: nothing left to answer.
		PlannedPressTime = TNumericLimits<double>::Max();
	}
	else if (Attack->StrikeTimes.IsValidIndex(Strike) && (PlannedAttackSerial != Boss.GetAttackSerial() || PlannedStrikeIndex != Strike))
	{
		PlannedAttackSerial = Boss.GetAttackSerial();
		PlannedStrikeIndex = Strike;

		// The cue is what the bot can see: the wind-up starting, or the previous strike of a series.
		const float CueOffset = Strike == 0 ? 0.f : Attack->StrikeTimes[Strike - 1];
		const double CueTime = Now - Boss.GetAttackElapsed() + CueOffset;
		// How long this attack takes from its cue is knowledge a practised player has; the bot
		// counts that interval from the cue, and counts longer intervals less precisely.
		const float Interval = Attack->StrikeTimes[Strike] - CueOffset;
		const float Error = Gaussian() * Profile.MotorNoise + Gaussian() * Profile.IntervalNoise * Interval;
		PlannedPressTime = FMath::Max(CueTime + Interval - Profile.AimLead + Error, CueTime + Profile.ReactionTime);
	}

	if (Now >= PlannedPressTime)
	{
		HoldGuardUntil = GetWorld()->GetTimeSeconds() + TapHoldTime;
		PlannedPressTime = TNumericLimits<double>::Max();
	}
}

void APlayerBotController::HandleHitResolved(const FHitResolution& Resolution)
{
	++OutcomeCounts[static_cast<int32>(Resolution.Outcome)];
	DamageTaken += Resolution.DamageDealt;
	if (Resolution.bHadPress)
	{
		SumOffsetMs += Resolution.PressOffsetMs;
		++NumOffsets;
	}
}

void APlayerBotController::WriteSummary()
{
	if (Profile.Name.IsNone() || !GetWorld())
	{
		return;
	}
	const FString SummaryPath = FPaths::ProjectSavedDir() / TEXT("Telemetry") / TEXT("summary.csv");
	FString Summary;
	if (!FPaths::FileExists(SummaryPath))
	{
		Summary = TEXT("profile,seconds,perfect,late,guard,hit,damage_taken,deaths,guard_breaks,boss_breaks,boss_kills,first_phase_s,first_kill_s,mean_offset_ms\n");
	}
	Summary += FString::Printf(TEXT("%s,%.0f,%d,%d,%d,%d,%.0f,%d,%d,%d,%d,%.0f,%.0f,%.1f\n"), *Profile.Name.ToString(), GetWorld()->GetTimeSeconds(),
		OutcomeCounts[static_cast<int32>(EHitOutcome::PerfectDeflect)], OutcomeCounts[static_cast<int32>(EHitOutcome::LateDeflect)],
		OutcomeCounts[static_cast<int32>(EHitOutcome::Guard)], OutcomeCounts[static_cast<int32>(EHitOutcome::Hit)],
		DamageTaken, NumDeaths, NumGuardBreaks, NumBossBreaks, NumBossKills, FirstPhaseSeconds, FirstKillSeconds, NumOffsets > 0 ? SumOffsetMs / NumOffsets : 0.0);
	FFileHelper::SaveStringToFile(Summary, *SummaryPath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);

	// One summary per run.
	Profile.Name = NAME_None;
}
