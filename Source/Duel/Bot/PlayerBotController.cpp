#include "Bot/PlayerBotController.h"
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

	const FBotProfile* FindProfile(const FString& Name)
	{
		static const FBotProfile Profiles[] =
		{
			// Name, Style, ReactionTime, TimingJitter, AimLead
			{ TEXT("Perfect"), EBotStyle::Timed, 0.f, 0.f, 0.075f },
			{ TEXT("Good"), EBotStyle::Timed, 0.25f, 0.06f, 0.075f },
			{ TEXT("Spammer"), EBotStyle::Spammer, 0.f, 0.f, 0.f },
			{ TEXT("Turtle"), EBotStyle::Turtle, 0.f, 0.f, 0.f },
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

	ExchangeLog = TEXT("time,attack,outcome,had_press,offset_ms,player_hp,player_posture\n");

	if (UCombatComponent* Combat = InPawn->FindComponentByClass<UCombatComponent>())
	{
		Combat->OnHitResolved.AddUObject(this, &APlayerBotController::HandleHitResolved);
		Combat->OnDied.AddWeakLambda(this, [this]() { ++NumDeaths; });
		Combat->OnPostureBroken.AddWeakLambda(this, [this]() { ++NumGuardBreaks; });
	}
	for (TActorIterator<AGreyboxBoss> It(GetWorld()); It; ++It)
	{
		It->GetCombat()->OnPostureBroken.AddWeakLambda(this, [this]() { ++NumBossBreaks; });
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

		// Stands in for lock-on until the camera stage: look at the boss, close the distance.
		SetControlRotation(FRotator(GetControlRotation().Pitch, ToBoss.Rotation().Yaw, 0.f));
		if (ToBoss.Size2D() > EngageDistance)
		{
			Inject(Input->MoveAction, FVector2D(0.f, 1.f));
		}

		switch (Profile.Style)
		{
		case EBotStyle::Timed:
			TickTimed(*Boss, Now);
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

		if (RunSeconds > 0.f && Now >= RunSeconds)
		{
			RunSeconds = 0.f;
			WriteSummary();
			FPlatformMisc::RequestExit(false);
		}
	}

	// Injected input is consumed by the input tick inside Super, in this same frame.
	Super::PlayerTick(DeltaTime);
}

void APlayerBotController::TickTimed(const AGreyboxBoss& Boss, double Now)
{
	const float TimeToImpact = Boss.GetTimeToImpact();
	if (TimeToImpact >= 0.f && !bPlannedThisSwing)
	{
		// The bot has just seen the wind-up. It aims for a moment before contact, misses that
		// moment by a random error, and in any case cannot act before its reaction time is up.
		bPlannedThisSwing = true;
		const double Aimed = Now + TimeToImpact - Profile.AimLead + Random.FRandRange(-Profile.TimingJitter, Profile.TimingJitter);
		PlannedPressTime = FMath::Max(Aimed, Now + Profile.ReactionTime);
	}

	if (bPlannedThisSwing && Now >= PlannedPressTime)
	{
		HoldGuardUntil = Now + TapHoldTime;
		PlannedPressTime = TNumericLimits<double>::Max();
	}

	if (Boss.GetPhase() == EGreyboxPhase::Idle)
	{
		bPlannedThisSwing = false;
	}
}

void APlayerBotController::HandleHitResolved(const FHitResolution& Resolution)
{
	++OutcomeCounts[static_cast<int32>(Resolution.Outcome)];
	if (Resolution.bHadPress)
	{
		SumOffsetMs += Resolution.PressOffsetMs;
		++NumOffsets;
	}

	const UCombatComponent* Combat = GetPawn() ? GetPawn()->FindComponentByClass<UCombatComponent>() : nullptr;
	ExchangeLog += FString::Printf(TEXT("%.3f,%s,%s,%d,%.1f,%.0f,%.0f\n"),
		Resolution.HitTime, *Resolution.AttackId.ToString(),
		*StaticEnum<EHitOutcome>()->GetNameStringByValue(static_cast<int64>(Resolution.Outcome)),
		Resolution.bHadPress ? 1 : 0, Resolution.PressOffsetMs,
		Combat ? Combat->GetHealth() : 0.f, Combat ? Combat->GetPosture() : 0.f);
}

void APlayerBotController::WriteSummary()
{
	if (Profile.Name.IsNone() || !GetWorld())
	{
		return;
	}
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Telemetry");
	const FString ProfileName = Profile.Name.ToString();
	FFileHelper::SaveStringToFile(ExchangeLog, *(Dir / FString::Printf(TEXT("%s_exchanges.csv"), *ProfileName)));

	const FString SummaryPath = Dir / TEXT("summary.csv");
	FString Summary;
	if (!FPaths::FileExists(SummaryPath))
	{
		Summary = TEXT("profile,seconds,perfect,late,guard,hit,deaths,guard_breaks,boss_breaks,mean_offset_ms\n");
	}
	Summary += FString::Printf(TEXT("%s,%.0f,%d,%d,%d,%d,%d,%d,%d,%.1f\n"), *ProfileName, GetWorld()->GetTimeSeconds(),
		OutcomeCounts[static_cast<int32>(EHitOutcome::PerfectDeflect)], OutcomeCounts[static_cast<int32>(EHitOutcome::LateDeflect)],
		OutcomeCounts[static_cast<int32>(EHitOutcome::Guard)], OutcomeCounts[static_cast<int32>(EHitOutcome::Hit)],
		NumDeaths, NumGuardBreaks, NumBossBreaks, NumOffsets > 0 ? SumOffsetMs / NumOffsets : 0.0);
	FFileHelper::SaveStringToFile(Summary, *SummaryPath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);

	// One summary per run.
	Profile.Name = NAME_None;
}
