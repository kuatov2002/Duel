#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Combat/CombatTypes.h"
#include "PlayerBotController.generated.h"

struct FBossTelegraph;
class UDuelInputConfig;
class UInputAction;

UENUM()
enum class EBotStyle : uint8
{
	Timed,   // reacts to each wind-up and times a press, with human delay and error
	Spammer, // mashes guard without looking at the attack
	Turtle,  // holds guard forever
	Roller,  // dodges whenever an attack comes, never guards
	Masher,  // attacks whenever the boss is in reach and never defends
	Scripted // presses a fixed list of buttons at fixed times, for captures (-BotScript=<name>)
};

struct FBotProfile
{
	FName Name;
	EBotStyle Style = EBotStyle::Timed;
	/** The bot cannot press sooner than this after the cue (start of a wind-up, or the previous strike of a series). */
	float ReactionTime = 0.f;
	/** Standard deviation of the press time that does not depend on how long the bot waited, in seconds. */
	float MotorNoise = 0.f;
	/** Standard deviation of the press time as a fraction of the wait from cue to contact: long waits are judged worse. */
	float IntervalNoise = 0.f;
	/** How long before contact the bot means to press. */
	float AimLead = 0.075f;
	/** Attacks while the boss recovers and delivers deathblows. Without it a bot can only survive. */
	bool bAttacks = false;
	/** Share of ordinary blows met with a held guard instead of a timed press. */
	float BlockShare = 0.f;
	/** Answers perilous attacks the way the game asks (jump or dodge a sweep, counter a thrust); otherwise it treats them as ordinary blows. */
	bool bKnowsPerilous = false;
	/** Heals when low. */
	bool bHeals = false;
	/** Attacks the boss's guard between its attacks too, not only its recoveries: holds the turn by pressure. */
	bool bPresses = false;
};

/**
 * Plays the game in place of a human for automated playtests. It is a PlayerController and
 * it only injects Enhanced Input actions, so every press goes through the same bindings as
 * a real pad. It never calls combat functions directly.
 *
 * The timed style models a practised player: it sees a cue (a wind-up starting), knows from
 * practice how long that attack takes, and counts from the cue. It does not read the contact
 * time from the game; its error grows with the length of the wait.
 *
 * Enable with -Bot=<Profile> on the command line or the bot.Profile console variable.
 * -BotSeconds=<N> ends the run after N seconds of game time, -BotSeed=<N> fixes the randomness.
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
	void TickTimed(const FBossTelegraph& Telegraph, double Now);
	void TickScript(double Now);
	float Gaussian();
	void HandleHitResolved(const FHitResolution& Resolution);
	/** Sends the planned answer to the strike: guard press, held guard, jump, dodge or counter. */
	void Answer(double Now);
	void WriteSummary();

	FBotProfile Profile;
	/** Scripted style: which script, and which of its taps have been sent. */
	FString ScriptName;
	uint32 FiredSteps = 0;
	FRandomStream Random;
	float RunSeconds = 0.f;

	UPROPERTY()
	TObjectPtr<const UDuelInputConfig> Input;

	// Timed style: one planned press per strike.
	int32 PlannedAttackSerial = INDEX_NONE;
	int32 PlannedStrikeIndex = INDEX_NONE;
	double PlannedPressTime = TNumericLimits<double>::Max();
	/**
	 * The bot counts on this clock, not on world time. It stops while the pawn is in hitstop,
	 * because the boss is frozen for the same time and a human counts from what is on screen.
	 */
	double PerceivedTime = 0.0;
	double HoldGuardUntil = 0.0;
	double NextProgressLog = 0.0;
	/** What the planned answer is: 'G' deflect, 'B' block, 'J' jump, 'D' dodge, 'C' counter. */
	TCHAR PlannedAnswer = 'G';
	double MoveToBossUntil = 0.0;
	FName LastHitBy;

	// Run totals.
	int32 OutcomeCounts[5] = {};
	int32 NumDeaths = 0;
	int32 NumGuardBreaks = 0;
	int32 NumBossBreaks = 0;
	int32 NumBossKills = 0;
	/** Game time of the first deathblow and of the first kill in this run; negative until they happen. */
	double FirstPhaseSeconds = -1.0;
	double FirstKillSeconds = -1.0;
	double FightStartTime = 0.0;
	float DamageTaken = 0.f;
	double SumOffsetMs = 0.0;
	int32 NumOffsets = 0;
	int32 AnswerCounts[5] = {}; // deflect press, block, jump, dodge, counter
	int32 NumAvoided = 0;
	int32 NumHeals = 0;
	/** The bot's own blows on the boss: on its guard, on its body, turned away by rule. */
	int32 BlowsOnGuard = 0;
	int32 BlowsOnBody = 0;
	int32 BlowsDeflected = 0;
	/** The boss opened by a full posture bar, and by an empty health bar. */
	int32 BreaksByPosture = 0;
	int32 BreaksByHealth = 0;
	/** Seconds the boss spent winding up and striking, recovering, standing on guard, and moving or waiting. */
	double BossSeconds[4] = {};
	float MaxOwnPosture = 0.f;
	TMap<FName, int32> DeathsByAttack;
};
