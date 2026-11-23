#include "Game/DuelGameMode.h"
#include "Bot/PlayerBotController.h"
#include "Combat/CombatComponent.h"
#include "Game/DuelDebugHUD.h"
#include "Game/DuelPlayerCharacter.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TimerManager.h"

ADuelGameMode::ADuelGameMode()
{
	DefaultPawnClass = ADuelPlayerCharacter::StaticClass();
	HUDClass = ADuelDebugHUD::StaticClass();
}

void ADuelGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// Decided before the player controller is spawned: a bot is a different controller class
	// on the same pawn, so everything below the controller is identical for bots and humans.
	FBotProfile Unused;
	PlayerControllerClass = APlayerBotController::GetRequestedProfile(Unused)
		? APlayerBotController::StaticClass()
		: APlayerController::StaticClass();
	Super::InitGame(MapName, Options, ErrorMessage);
}

void ADuelGameMode::RegisterPlayer(UCombatComponent* PlayerCombat)
{
	// Bot runs overwrite one file per profile; every human session keeps its own file.
	FBotProfile Bot;
	const FString Name = APlayerBotController::GetRequestedProfile(Bot)
		? Bot.Name.ToString()
		: FString::Printf(TEXT("Human_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	ExchangeLogPath = FPaths::ProjectSavedDir() / TEXT("Telemetry") / FString::Printf(TEXT("%s_exchanges.csv"), *Name);
	ExchangeLog = TEXT("time,event,attack,outcome,had_press,offset_ms,perfect_window_ms,damage,player_hp,player_posture\n");

	LoggedCombat = PlayerCombat;
	PlayerCombat->OnHitResolved.AddWeakLambda(this, [this](const FHitResolution& Resolution) { LogExchange(TEXT("hit"), Resolution); });
	PlayerCombat->OnExchangeAmended.AddWeakLambda(this, [this](const FHitResolution& Resolution) { LogExchange(TEXT("late_press"), Resolution); });
	PlayerCombat->OnDied.AddUObject(this, &ADuelGameMode::NotifyPlayerDied);
}

void ADuelGameMode::LogExchange(const TCHAR* Event, const FHitResolution& Resolution)
{
	const UCombatComponent* Combat = LoggedCombat.Get();
	ExchangeLog += FString::Printf(TEXT("%.3f,%s,%s,%s,%d,%.1f,%.0f,%.0f,%.0f,%.0f\n"),
		Resolution.HitTime, Event, *Resolution.AttackId.ToString(),
		*StaticEnum<EHitOutcome>()->GetNameStringByValue(static_cast<int64>(Resolution.Outcome)),
		Resolution.bHadPress ? 1 : 0, Resolution.PressOffsetMs, Resolution.PerfectWindowMs, Resolution.DamageDealt,
		Combat ? Combat->GetHealth() : 0.f, Combat ? Combat->GetPosture() : 0.f);
}

void ADuelGameMode::WriteExchangeLog()
{
	if (!ExchangeLogPath.IsEmpty())
	{
		FFileHelper::SaveStringToFile(ExchangeLog, *ExchangeLogPath);
	}
}

void ADuelGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	WriteExchangeLog();
	Super::EndPlay(EndPlayReason);
}

void ADuelGameMode::NotifyPlayerDied()
{
	// Also a save point: a crash later in the session loses nothing recorded so far.
	WriteExchangeLog();
	GetWorldTimerManager().SetTimer(RestartTimer, this, &ADuelGameMode::RestartFight, RestartDelay, false);
}

void ADuelGameMode::RestartFight()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (UCombatComponent* Combat = It->FindComponentByClass<UCombatComponent>())
		{
			Combat->ResetCombatState();
		}
	}
}
