#include "Game/DuelGameMode.h"
#include "Bot/PlayerBotController.h"
#include "Combat/CombatComponent.h"
#include "Game/DuelDebugHUD.h"
#include "Game/DuelPlayerCharacter.h"
#include "EngineUtils.h"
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

void ADuelGameMode::NotifyPlayerDied()
{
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
