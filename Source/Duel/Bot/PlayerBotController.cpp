#include "Bot/PlayerBotController.h"
#include "Game/LockOnComponent.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Game/DuelBossCharacter.h"
#include "Duel.h"
#include "Game/DuelInputConfig.h"
#include "Game/DuelSettings.h"
#include "Bot/BossTelegraph.h"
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
	/** A dodge is pressed this long before the blade: the blow then falls inside the step's invulnerable frames (2 to 10). */
	constexpr float DodgeLead = 0.1f;

	const FBotProfile* FindProfile(const FString& Name)
	{
		static const FBotProfile Profiles[] =
		{
			// Name, Style, ReactionTime, MotorNoise, IntervalNoise, AimLead, bAttacks, BlockShare, bKnowsPerilous, bHeals
			{ TEXT("Perfect"), EBotStyle::Timed, 0.f, 0.f, 0.f, 0.075f, true, 0.f, true, true },
			// Starting guess; to be replaced by the values Scripts/AnalyzeOffsets.py prints for a human session.
			{ TEXT("Good"), EBotStyle::Timed, 0.25f, 0.035f, 0.07f, 0.075f, true, 0.25f, true, true },
			{ TEXT("Spammer"), EBotStyle::Spammer, 0.f, 0.f, 0.f, 0.f, true },
			{ TEXT("Turtle"), EBotStyle::Turtle, 0.f, 0.f, 0.f, 0.f, true },
			{ TEXT("Roller"), EBotStyle::Roller, 0.25f, 0.035f, 0.07f, 0.075f, true },
			// One-tactic probes: none of them may win a fight (Docs/DESIGN_GAP.md).
			// Deflects everything with perfect timing and knows no other answer.
			{ TEXT("Deflector"), EBotStyle::Timed, 0.f, 0.f, 0.f, 0.075f, true, 0.f, false, true },
			{ TEXT("Masher"), EBotStyle::Masher, 0.f, 0.f, 0.f, 0.f, true },
			// The Perfect bot that also keeps hitting the boss's guard between its attacks.
			{ TEXT("Presser"), EBotStyle::Timed, 0.f, 0.f, 0.f, 0.075f, true, 0.f, true, true, true },
			{ TEXT("Script"), EBotStyle::Scripted, 0.f, 0.f, 0.f, 0.f },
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

namespace
{
	/** One press of a script: what, when (seconds of game time), and for how long (0 = a tap). */
	struct FScriptStep
	{
		float At;
		float Hold;
		TCHAR What; // A attack, G guard, D dodge, J jump, H heal, L lock-on, M move
		FVector2D Stick;
	};

	// Fixed inputs for Scripts/FeelCapture.ps1: the same presses on the same frames every run,
	// so a capture can be compared with the one before a change.
	TConstArrayView<FScriptStep> FindScript(const FString& Name)
	{
		static const FScriptStep Combo[] = { { 1.0f, 0.f, 'A' }, { 1.5f, 0.f, 'A' }, { 1.85f, 0.f, 'A' } };
		static const FScriptStep RunStop[] = { { 1.0f, 1.0f, 'M', FVector2D(0.f, 1.f) }, { 3.0f, 0.6f, 'M', FVector2D(1.f, 0.f) } };
		static const FScriptStep Strafe[] = { { 0.7f, 0.f, 'L' }, { 1.2f, 0.9f, 'M', FVector2D(-1.f, 0.f) }, { 2.3f, 0.9f, 'M', FVector2D(1.f, 0.f) }, { 3.4f, 0.7f, 'M', FVector2D(0.f, -1.f) } };
		// A tap, a second tap while the first one's guard is still up (the flick alone), then a hold.
		static const FScriptStep Guard[] = { { 1.0f, 0.05f, 'G' }, { 1.3f, 0.05f, 'G' }, { 2.4f, 1.0f, 'G' } };
		static const FScriptStep Steps[] = {
			{ 0.7f, 0.f, 'L' },
			{ 1.2f, 0.3f, 'M', FVector2D(0.f, -1.f) }, { 1.3f, 0.f, 'D' },
			{ 2.1f, 0.3f, 'M', FVector2D(-1.f, 0.f) }, { 2.2f, 0.f, 'D' },
			{ 3.0f, 0.3f, 'M', FVector2D(1.f, 0.f) }, { 3.1f, 0.f, 'D' },
			{ 3.9f, 0.3f, 'M', FVector2D(0.f, 1.f) }, { 4.0f, 0.f, 'D' } };
		// Walk up to the opponent, then strike.
		static const FScriptStep Approach[] = { { 0.7f, 0.f, 'L' }, { 1.0f, 0.75f, 'M', FVector2D(0.f, 1.f) }, { 2.2f, 0.f, 'A' }, { 2.7f, 0.f, 'A' }, { 3.05f, 0.f, 'A' } };
		// Stand on guard: for looking at the pose from every side (-FeelOrbit).
		static const FScriptStep HoldGuard[] = { { 0.6f, 5.f, 'G' } };
		if (Name == TEXT("HoldGuard")) { return HoldGuard; }
		if (Name == TEXT("Combo")) { return Combo; }
		if (Name == TEXT("RunStop")) { return RunStop; }
		if (Name == TEXT("Strafe")) { return Strafe; }
		if (Name == TEXT("Guard")) { return Guard; }
		if (Name == TEXT("Steps")) { return Steps; }
		if (Name == TEXT("Approach")) { return Approach; }
		return {};
	}
}

void APlayerBotController::TickScript(double Now)
{
	const TConstArrayView<FScriptStep> Script = FindScript(ScriptName);
	for (int32 Index = 0; Index < Script.Num(); ++Index)
	{
		const FScriptStep& Step = Script[Index];
		const UInputAction* Action = Step.What == 'A' ? Input->AttackAction : Step.What == 'G' ? Input->GuardAction : Step.What == 'D' ? Input->DodgeAction
			: Step.What == 'J' ? Input->JumpAction : Step.What == 'H' ? Input->HealAction : Step.What == 'L' ? Input->LockOnAction : Input->MoveAction;
		const FVector2D Value = Step.What == 'M' ? Step.Stick : FVector2D(1.f, 0.f);
		if (Step.Hold > 0.f)
		{
			if (Now >= Step.At && Now < Step.At + Step.Hold)
			{
				Inject(Action, Value);
			}
		}
		else if (Now >= Step.At && !(FiredSteps & (1u << Index)))
		{
			FiredSteps |= 1u << Index;
			Inject(Action, Value);
		}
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
	FParse::Value(FCommandLine::Get(), TEXT("BotScript="), ScriptName);
	Input = UDuelSettings::Get().InputConfig.LoadSynchronous();

	int32 Seed = 1;
	FParse::Value(FCommandLine::Get(), TEXT("BotSeed="), Seed);
	Random.Initialize(Seed);
	FParse::Value(FCommandLine::Get(), TEXT("BotSeconds="), RunSeconds);

	if (UCombatComponent* Combat = InPawn->FindComponentByClass<UCombatComponent>())
	{
		Combat->OnHitResolved.AddUObject(this, &APlayerBotController::HandleHitResolved);
		Combat->OnDied.AddWeakLambda(this, [this]()
		{
			++NumDeaths;
			++DeathsByAttack.FindOrAdd(LastHitBy);
		});
		Combat->OnActionStarted.AddWeakLambda(this, [this](const UActionData* Action)
		{
			if (Action && Action->HealFraction > 0.f)
			{
				++NumHeals;
			}
		});
		Combat->OnPostureBroken.AddWeakLambda(this, [this]() { ++NumGuardBreaks; });
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UCombatComponent* BossCombat = Cast<IBossTelegraphSource>(*It) ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (!BossCombat)
		{
			continue;
		}
		BossCombat->OnPostureBroken.AddWeakLambda(this, [this, BossCombat]()
		{
			++NumBossBreaks;
			++(BossCombat->GetPosture() >= BossCombat->GetData().MaxPosture ? BreaksByPosture : BreaksByHealth);
		});
		BossCombat->OnHitResolved.AddWeakLambda(this, [this](const FHitResolution& Resolution)
		{
			++(Resolution.bAutoDeflected || Resolution.Outcome == EHitOutcome::PerfectDeflect ? BlowsDeflected
				: Resolution.Outcome == EHitOutcome::Guard ? BlowsOnGuard : BlowsOnBody);
		});
		BossCombat->OnLifeLost.AddWeakLambda(this, [this]()
		{
			if (FirstPhaseSeconds < 0.0)
			{
				FirstPhaseSeconds = GetWorld()->GetTimeSeconds() - FightStartTime;
			}
		});
		BossCombat->OnDied.AddWeakLambda(this, [this]()
		{
			++NumBossKills;
			if (FirstKillSeconds < 0.0)
			{
				FirstKillSeconds = GetWorld()->GetTimeSeconds() - FightStartTime;
			}
		});
		BossCombat->OnReset.AddWeakLambda(this, [this]() { FightStartTime = GetWorld()->GetTimeSeconds(); });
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
	if (BotPawn && Input && Profile.Style == EBotStyle::Scripted)
	{
		TickScript(GetWorld()->GetTimeSeconds());
		Super::PlayerTick(DeltaTime);
		return;
	}
	// The opponent is whatever telegraphs: the cube and the sword boss are the same to the bot.
	const AActor* Boss = nullptr;
	const IBossTelegraphSource* Source = nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It && !Source; ++It)
	{
		Boss = *It;
		Source = Cast<IBossTelegraphSource>(*It);
	}
	const UCombatComponent* BossCombat = Source ? Boss->FindComponentByClass<UCombatComponent>() : nullptr;

	if (BotPawn && BossCombat && Input)
	{
		FBossTelegraph Telegraph;
		Source->GetTelegraph(Telegraph);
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
		const float Reach = EngageDistance * Boss->GetActorScale3D().X;
		if (ToBoss.Size2D() > Reach || Now < MoveToBossUntil)
		{
			Inject(Input->MoveAction, FVector2D(0.f, 1.f));
		}

		switch (Profile.Style)
		{
		case EBotStyle::Timed:
			PerceivedTime += DeltaTime * BotPawn->CustomTimeDilation;
			TickTimed(Telegraph, PerceivedTime);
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
		case EBotStyle::Roller:
			PerceivedTime += DeltaTime * BotPawn->CustomTimeDilation;
			TickTimed(Telegraph, PerceivedTime);
			break;
		default:
			break;
		}
		BossSeconds[Telegraph.StrikeTimes.Num() > 0 && !Telegraph.bRecovering ? 0 : Telegraph.bRecovering ? 1 : Telegraph.bGuarding ? 2 : 3] += DeltaTime;

		// Low on health with the boss not swinging: drink.
		const UCombatComponent* Own = BotPawn->FindComponentByClass<UCombatComponent>();
		MaxOwnPosture = FMath::Max(MaxOwnPosture, Own ? Own->GetPosture() : 0.f);
		if (Profile.bHeals && Own && Own->GetHealth() < Own->GetData().MaxHealth * 0.4f && Own->GetHealChargesLeft() > 0
			&& !Own->IsActionActive() && (Telegraph.StrikeTimes.Num() == 0 || Telegraph.bRecovering))
		{
			Inject(Input->HealAction, FVector2D(1.f, 0.f));
		}

		if (Now < HoldGuardUntil)
		{
			Inject(Input->GuardAction, FVector2D(1.f, 0.f));
		}

		// Its turn: the boss is recovering or open. One tap per interval; the game's own buffer
		// and combo window turn the taps into a combo, and a tap next to an open boss into a deathblow.
		const bool bBossOpen = BossCombat->IsPostureBroken() || Telegraph.bRecovering || Profile.Style == EBotStyle::Masher
			|| (Profile.bPresses && Telegraph.StrikeTimes.Num() == 0);
		if (Profile.bAttacks && bBossOpen && !BossCombat->IsDead() && ToBoss.Size2D() < AttackDistance * Boss->GetActorScale3D().X
			&& FMath::Fmod(Now, static_cast<double>(AttackTapInterval)) < AttackTapInterval * 0.3)
		{
			Inject(Input->AttackAction, FVector2D(1.f, 0.f));
		}

		if (Now >= NextProgressLog)
		{
			// A long headless run says where it is, so a stall can be told from slowness.
			NextProgressLog = Now + 10.0;
			const UCombatComponent* Self = BotPawn->FindComponentByClass<UCombatComponent>();
			UE_LOG(LogDuel, Display, TEXT("BotProgress t=%.0f boss_hp=%.0f boss_posture=%.0f boss_lives=%d player_hp=%.0f deaths=%d kills=%d boss_action=%s player_action=%s boss_at=%s player_at=%s guard=%d broken=%d"),
				Now, BossCombat->GetHealth(), BossCombat->GetPosture(), BossCombat->GetLivesLeft(), Self->GetHealth(), NumDeaths, NumBossKills,
				*GetNameSafe(BossCombat->GetCurrentAction()), *GetNameSafe(Self->GetCurrentAction()), *Boss->GetActorLocation().ToCompactString(), *BotPawn->GetActorLocation().ToCompactString(),
				BossCombat->IsGuardHeld() ? 1 : 0, BossCombat->IsPostureBroken() ? 1 : 0);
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

void APlayerBotController::TickTimed(const FBossTelegraph& Boss, double Now)
{
	const int32 Strike = Boss.NextStrike;
	if (Boss.StrikeTimes.Num() == 0)
	{
		// The attack ended or was interrupted: nothing left to answer.
		PlannedPressTime = TNumericLimits<double>::Max();
	}
	else if (Boss.StrikeTimes.IsValidIndex(Strike) && (PlannedAttackSerial != Boss.AttackSerial || PlannedStrikeIndex != Strike))
	{
		PlannedAttackSerial = Boss.AttackSerial;
		PlannedStrikeIndex = Strike;

		// The cue is what the bot can see: the wind-up starting, or the previous strike of a series.
		const float CueOffset = Strike == 0 ? 0.f : Boss.StrikeTimes[Strike - 1];
		const double CueTime = Now - Boss.Elapsed + CueOffset;
		// How long this attack takes from its cue is knowledge a practised player has; the bot
		// counts that interval from the cue, and counts longer intervals less precisely.
		const float Interval = Boss.StrikeTimes[Strike] - CueOffset;
		const float Error = Gaussian() * Profile.MotorNoise + Gaussian() * Profile.IntervalNoise * Interval;
		// Each answer has its own moment: a deflect just before the blade, a guard well before,
		// a jump or a dodge early enough to be in the air or the invulnerable frames.
		float Lead = Profile.AimLead;
		if (Profile.Style == EBotStyle::Roller)
		{
			PlannedAnswer = 'D';
			Lead = DodgeLead;
		}
		else if (Profile.bKnowsPerilous && Boss.Perilous == EPerilousType::Sweep)
		{
			PlannedAnswer = 'J';
			Lead = 0.3f;
		}
		else if (Profile.bKnowsPerilous && Boss.Perilous == EPerilousType::Crush)
		{
			PlannedAnswer = 'D';
			Lead = DodgeLead;
		}
		else if (Profile.bKnowsPerilous && Boss.Perilous == EPerilousType::Thrust && Strike == 0)
		{
			PlannedAnswer = 'C';
			Lead = 0.3f;
		}
		else
		{
			PlannedAnswer = Random.FRand() < Profile.BlockShare && Boss.Perilous == EPerilousType::None ? 'B' : 'G';
			Lead = PlannedAnswer == 'B' ? 0.35f : Profile.AimLead;
		}
		PlannedPressTime = FMath::Max(CueTime + Interval - Lead + Error, CueTime + Profile.ReactionTime);
	}

	if (Now >= PlannedPressTime)
	{
		Answer(GetWorld()->GetTimeSeconds());
		PlannedPressTime = TNumericLimits<double>::Max();
	}
}

void APlayerBotController::Answer(double Now)
{
	switch (PlannedAnswer)
	{
	case 'B':
		// Held through the blow: a block, not a deflect (the press is early on purpose).
		HoldGuardUntil = Now + 0.6;
		++AnswerCounts[1];
		break;
	case 'J':
		Inject(Input->JumpAction, FVector2D(1.f, 0.f));
		++AnswerCounts[2];
		break;
	case 'D':
		// Locked on, the dodge goes back unless the stick says otherwise: away from the blade.
		Inject(Input->MoveAction, FVector2D(0.f, -1.f));
		Inject(Input->DodgeAction, FVector2D(1.f, 0.f));
		++AnswerCounts[3];
		break;
	case 'C':
		// Into the thrust: the stick towards the boss and a dodge (the game turns it into the counter).
		MoveToBossUntil = Now + 0.1;
		Inject(Input->MoveAction, FVector2D(0.f, 1.f));
		Inject(Input->DodgeAction, FVector2D(1.f, 0.f));
		++AnswerCounts[4];
		break;
	default:
		HoldGuardUntil = Now + TapHoldTime;
		++AnswerCounts[0];
		break;
	}
}

void APlayerBotController::HandleHitResolved(const FHitResolution& Resolution)
{
	++OutcomeCounts[static_cast<int32>(Resolution.Outcome)];
	if (Resolution.Outcome == EHitOutcome::Hit)
	{
		LastHitBy = Resolution.AttackId;
	}
	NumAvoided += Resolution.Outcome == EHitOutcome::Avoided ? 1 : 0;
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

	// What the bot answered with, what killed it, and how much of the fight each boss attack took.
	FString Detail = FString::Printf(TEXT("profile=%s seconds=%.0f attempts=%d wins=%d deaths=%d heals=%d avoided=%d answers: deflect=%d block=%d jump=%d dodge=%d counter=%d\n"),
		*Profile.Name.ToString(), GetWorld()->GetTimeSeconds(), NumDeaths + NumBossKills, NumBossKills, NumDeaths, NumHeals, NumAvoided,
		AnswerCounts[0], AnswerCounts[1], AnswerCounts[2], AnswerCounts[3], AnswerCounts[4]);
	const double BossTotal = FMath::Max(1.0, BossSeconds[0] + BossSeconds[1] + BossSeconds[2] + BossSeconds[3]);
	Detail += FString::Printf(TEXT("own_blows: guard=%d body=%d deflected=%d boss_breaks: posture=%d health=%d guard_breaks=%d max_own_posture=%.0f boss_time: attack=%.0f recover=%.0f guard=%.0f move=%.0f\n"),
		BlowsOnGuard, BlowsOnBody, BlowsDeflected, BreaksByPosture, BreaksByHealth, NumGuardBreaks, MaxOwnPosture,
		100.0 * BossSeconds[0] / BossTotal, 100.0 * BossSeconds[1] / BossTotal, 100.0 * BossSeconds[2] / BossTotal, 100.0 * BossSeconds[3] / BossTotal);
	Detail += TEXT("deaths_by_attack:");
	for (const TPair<FName, int32>& Pair : DeathsByAttack)
	{
		Detail += FString::Printf(TEXT(" %s=%d"), *Pair.Key.ToString(), Pair.Value);
	}
	for (TActorIterator<ADuelBossCharacter> It(GetWorld()); It; ++It)
	{
		// At each cut of a series: went on / stopped, by what the blow before it did.
		const int32* Answers = It->GetAnswerCounts();
		Detail += FString::Printf(TEXT("\npressure_answers: counter=%d step_back=%d by_the_clock=%d"), Answers[0], Answers[1], Answers[2]);
		const int32* Cuts = It->GetCutCounts();
		Detail += FString::Printf(TEXT("\nseries_cuts: evaded=%d/%d deflected=%d/%d guarded=%d/%d landed=%d/%d"), Cuts[0], Cuts[1], Cuts[2], Cuts[3], Cuts[4], Cuts[5], Cuts[6], Cuts[7]);
	}
	Detail += TEXT("\nattack_seconds:");
	for (TActorIterator<ADuelBossCharacter> It(GetWorld()); It; ++It)
	{
		for (const TPair<FName, float>& Pair : It->GetAttackSeconds())
		{
			Detail += FString::Printf(TEXT(" %s=%.1f"), *Pair.Key.ToString(), Pair.Value);
		}
	}
	Detail += TEXT("\n");
	FFileHelper::SaveStringToFile(Detail, *(FPaths::ProjectSavedDir() / TEXT("Telemetry") / FString::Printf(TEXT("%s_detail.txt"), *Profile.Name.ToString())));

	// One summary per run.
	Profile.Name = NAME_None;
}
