#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DuelGameMode.generated.h"

/** Owns the death and restart loop. Restart resets state in place; the level is never reloaded. */
UCLASS()
class DUEL_API ADuelGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADuelGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	void NotifyPlayerDied();

	/** Resets every fighter in the world to its spawn state. */
	void RestartFight();

	UPROPERTY(EditDefaultsOnly, Category = "Duel", meta = (ClampMin = 0, Units = "s"))
	float RestartDelay = 1.5f;

private:
	FTimerHandle RestartTimer;
};
