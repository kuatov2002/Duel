#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Combat/CombatTypes.h"
#include "DuelGameMode.generated.h"

class UCombatComponent;

/** Owns the death and restart loop and the per-session exchange log. Restart resets state in place; the level is never reloaded. */
UCLASS()
class DUEL_API ADuelGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADuelGameMode();

	virtual void StartPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	/** Called by the player pawn: starts logging its exchanges and watches for its death. */
	void RegisterPlayer(UCombatComponent* PlayerCombat);

	/** Either fighter died: the fight restarts after RestartDelay, or after VictoryDelay when the player won. */
	void NotifyFightOver(bool bPlayerWon = false);

	/** Resets every fighter in the world to its spawn state. */
	void RestartFight();

	// The player's death clip (Hit_Combat_Death) reaches the floor at 1.7 s.
	UPROPERTY(EditDefaultsOnly, Category = "Duel", meta = (ClampMin = 0, Units = "s"))
	float RestartDelay = 2.2f;

	/** A won fight is left on screen a little longer before it starts again. */
	UPROPERTY(EditDefaultsOnly, Category = "Duel", meta = (ClampMin = 0, Units = "s"))
	float VictoryDelay = 3.f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void LogExchange(const TCHAR* Event, const FHitResolution& Resolution);
	void WriteExchangeLog();

	FTimerHandle RestartTimer;

	/** One CSV row per hit taken, plus a row for every press that came just too late (section 13.8). */
	FString ExchangeLog;
	FString ExchangeLogPath;
	TWeakObjectPtr<UCombatComponent> LoggedCombat;
};
