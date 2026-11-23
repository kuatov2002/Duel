#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Combat/CombatTypes.h"
#include "PlayerBotController.generated.h"

class AGreyboxBoss;
class UDuelInputConfig;
class UInputAction;

UENUM()
enum class EBotStyle : uint8
{
	Timed,   // times each press to the strike, with a human reaction delay and timing error
	Spammer, // mashes guard without looking at the attack
	Turtle   // holds guard forever
};

struct FBotProfile
{
	FName Name;
	EBotStyle Style = EBotStyle::Timed;
	/** The bot cannot press sooner than this after a wind-up starts. */
	float ReactionTime = 0.f;
	/** Each press lands within plus or minus this of the moment the bot aimed for. */
	float TimingJitter = 0.f;
	/** How long before contact the bot aims to press. */
	float AimLead = 0.075f;
};

/**
 * Plays the game in place of a human for automated playtests. It is a PlayerController and
 * it only injects Enhanced Input actions, so every press goes through the same bindings as
 * a real pad. It never calls combat functions directly.
 *
 * Enable with -Bot=<Profile> on the command line or the bot.Profile console variable.
 * -BotSeconds=<N> ends the run after N seconds of game time, -BotSeed=<N> fixes the timing errors.
 */
UCLASS()
class DUEL_API APlayerBotController : public APlayerController
{
	GENERATED_BODY()

public:
	/** False when no bot was requested or the profile name is unknown. */
	static bool GetRequestedProfile(FBotProfile& OutProfile);

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Inject(const UInputAction* Action, const FVector2D& Value);
	void TickTimed(const AGreyboxBoss& Boss, double Now);
	void HandleHitResolved(const FHitResolution& Resolution);
	void WriteSummary();

	FBotProfile Profile;
	FRandomStream Random;
	float RunSeconds = 0.f;

	UPROPERTY()
	TObjectPtr<const UDuelInputConfig> Input;

	// Timed style: one planned press per wind-up.
	bool bPlannedThisSwing = false;
	double PlannedPressTime = 0.0;
	double HoldGuardUntil = 0.0;

	// Run totals.
	int32 OutcomeCounts[5] = {};
	int32 NumDeaths = 0;
	int32 NumGuardBreaks = 0;
	int32 NumBossBreaks = 0;
	double SumOffsetMs = 0.0;
	int32 NumOffsets = 0;
	FString ExchangeLog;
};
