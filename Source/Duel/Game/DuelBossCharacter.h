#pragma once

#include "CoreMinimal.h"
#include "Bot/BossTelegraph.h"
#include "Game/DuelFighter.h"
#include "DuelBossCharacter.generated.h"

class UActionData;
class UCombatComponent;
struct FBossAttackRule;
struct FBossLink;
struct FHitResolution;

/**
 * The boss: the same fighter as the player (same skeleton, combat component and weapon trace),
 * built from its own data asset: bigger, another colour, its own pack.
 *
 * Its brain is a loop, not a tree (DECISIONS, D36 and D50): face the opponent, close the
 * distance or circle it, guard while standing, and when the pause runs out pick an attack by the
 * data's rules (range, angle, phase, opening, no repeats) with the player's habits weighed in.
 * Everything about an attack itself (wind-up, blows, tracking, super armor, recovery) is in its montage.
 *
 * An attack is one clip of the pack. A series is made as it goes (DECISIONS, D59): where the pack's
 * author cut the clip to join the next, the boss either starts that next clip or lets this one
 * run out into its recovery.
 */
UCLASS()
class DUEL_API ADuelBossCharacter : public ADuelFighter, public IBossTelegraphSource
{
	GENERATED_BODY()

public:
	ADuelBossCharacter();

	virtual void Tick(float DeltaTime) override;
	virtual void GetTelegraph(FBossTelegraph& Out) const override;

	/** The fighter the boss is fighting: the nearest living one. */
	AActor* FindTarget() const;
	virtual AActor* GetAttackTarget() const override { return FindTarget(); }

	/** A perilous thrust is on its way and its blow has not landed yet: a dodge into it now is a counter. */
	bool IsThrustIncoming() const;

	/** 1, or 2 after the first deathblow. */
	int32 GetPhase() const { return Phase; }

	/**
	 * How the series went at their cuts, for the bot report: by what the blow before the cut did
	 * (evaded, deflected, guarded, landed), how often the boss went on and how often it stopped.
	 */
	const int32* GetCutCounts() const { return &CutCounts[0][0]; }

	/** How the boss answered pressure: with the quick blow, with the leap back; and attacks it began by the clock while under the blade. */
	const int32* GetAnswerCounts() const { return AnswerCounts; }

	/** Seconds spent in each attack (by attack id) since the start: how much of the fight each series takes. */
	const TMap<FName, float>& GetAttackSeconds() const { return AttackSeconds; }

	UPROPERTY(EditAnywhere, Category = "Boss")
	float IdleTurnRate = 360.f;

	/** Pause between attacks (CombatDesign 9.4); phase 2 is shorter. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeMin = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeMax = 1.6f;

	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, ClampMax = 1))
	float Phase2PauseScale = 0.7f;

	/** Pause before the answer to a blow the boss deflected by rule, and before punishing a broken guard. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float CounterDelay = 0.15f;

	/**
	 * A blow of the opponent's touched the boss (its guard or its body) this recently: it is under
	 * pressure. It starts nothing by the clock then; its answer is the blow it turns away and what
	 * follows it (DECISIONS, D61).
	 */
	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 0, Units = "s"))
	float PressureSeconds = 0.8f;

	/** Once the pressure stops the boss takes its turn no later than this. */
	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 0, Units = "s"))
	float PressureAnswerDelay = 0.3f;

	/** Blows in a row the boss takes on its guard before it turns the next one away: while its posture is whole, and once it is worn. */
	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 1))
	int32 BlowsBeforeAnswer = 2;

	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 1))
	int32 BlowsBeforeAnswerWorn = 3;

	/** Having turned a blow away the boss strikes at once, or, this often and always when worn, leaps back to come in from a distance. */
	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 0, ClampMax = 1))
	float StepBackChance = 0.3f;

	/** A worn boss that has leapt back stays out this long to let its posture run down, unless it is pressed again. */
	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 0, Units = "s"))
	float BreatherSeconds = 2.f;

	/** The leap back needs this much clear floor behind the boss. */
	UPROPERTY(EditAnywhere, Category = "Boss|Pressure", meta = (ClampMin = 0, Units = "cm"))
	float StepBackRoom = 750.f;

	/** The first seconds of a fight: only the attacks marked for the opening (simple, long wind-ups). */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float OpeningSeconds = 40.f;

	/** Beyond this the boss closes in; inside it the boss circles and guards. Centre to centre. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "cm"))
	float EngageDistance = 420.f;

	/** How likely the boss is to go on after a blow that can be followed, in each phase; each further blow is less likely. */
	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float ChainChance = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float ChainChancePhase2 = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float ChainDecay = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 1))
	int32 MaxChainLength = 4;

	/** Added to the chance to go on against an opponent who only blocks, and taken off it when the boss's own posture is worn. */
	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float PassiveChainBonus = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float WornChainPenalty = 0.25f;

	/** The boss's posture, as a share of the bar, from which it counts as worn: shorter series, a longer turn for the opponent. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, ClampMax = 1))
	float WornPosture = 0.6f;

	/**
	 * A last blow that was only blocked, or that landed, has not cost the boss its turn: this is how
	 * likely it presses on anyway, and how likely when the opponent's guard is close to breaking.
	 */
	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float PressChance = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, ClampMax = 1))
	float PressChanceNearBreak = 0.8f;

	/**
	 * The first stretch of a fight keeps to the series the player can learn; the links that break
	 * the habit (a thrust where the overhead used to come, the held blow) wait this long, unless the
	 * player gives the boss a reason sooner by only blocking.
	 */
	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, Units = "s"))
	float VarietySeconds = 90.f;

	/** Further than this from the opponent a series goes on only by a link that covers ground. Centre to centre, before the body's scale. */
	UPROPERTY(EditAnywhere, Category = "Boss|Series", meta = (ClampMin = 0, Units = "cm"))
	float ChainReach = 380.f;

	/** The boss starts no attacks of its own and only answers a blow it deflected (-BossPassive). */
	UPROPERTY(EditAnywhere, Category = "Boss")
	bool bPassive = false;

	/** The player's counter to a thrust, by attack id, and how much posture it takes (CombatDesign 2.6). */
	UPROPERTY(EditAnywhere, Category = "Boss")
	FName CounterAttackId = TEXT("Counter");

	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0))
	float CounterPosture = 30.f;

	/** 0 = different every run. -BotSeed on the command line overrides it. */
	UPROPERTY(EditAnywhere, Category = "Boss")
	int32 RandomSeed = 0;

protected:
	virtual void BeginPlay() override;
	virtual UCombatantData* LoadDefaultData() const override;

private:
	const UActionData* PickAttack(float Distance, float Angle);
	void StartAttack(const UActionData* Attack, bool bChained = false);
	/** The ways on out of an attack in this phase. */
	void WaysOutOf(const UActionData* Attack, TArray<const FBossLink*, TInlineAllocator<8>>& Out) const;
	/** Whether the boss means to go on after the blow it is starting. Settled before the blow lands. */
	bool RollGoOn();
	/** At the cut, knowing what the blow did: the way on, or null to let the clip run out. */
	const FBossLink* ChooseWay(float Distance);
	/** What became of the blow of the current attack: nothing answers for one that met no one. */
	enum class EBlow : uint8 { Evaded, Deflected, Guarded, Landed };
	EBlow LastBlow() const;
	/** The opponent has been taking blows on a held guard instead of answering them. */
	bool IsTargetPassive() const;
	/** The teaching seconds of the first fight of a session. */
	bool IsOpening() const;
	static const FBossLink* PickByWeight(const TArray<const FBossLink*, TInlineAllocator<8>>& Ways, const TArray<float, TInlineAllocator<8>>& Weights, FRandomStream& Random);
	/** An attack or a lead-in to one, as opposed to a reaction. */
	bool IsAttack(const UActionData* Action) const;
	/** Seconds since the current action began, on the boss's own clock. */
	float ActionElapsed() const;
	void HandleHitTaken(const FHitResolution& Resolution);
	void RestartPause();
	bool IsUnderPressure() const;
	/** Clear floor for this far in a direction. */
	bool HasRoom(const FVector& Direction, float Room) const;
	/** Second phase: out of the opponent's reach, to a side that has room. False if there is none. */
	bool Evade();
	bool IsWorn() const;
	bool HasRoomBehind() const;
	void WatchTarget(UCombatComponent* TargetCombat);
	void SetPerilousSignal(bool bOn);
	const FBossAttackRule* FindRule(const UActionData* Action) const;

	FTransform SpawnTransform;
	FRandomStream Random;

	float PauseLeft = 0.f;
	bool bWasActing = false;
	bool bTargetWasBroken = false;
	bool bCounterPending = false;
	/** The boss turned a blow away and will leap back instead of striking. */
	bool bStepBackPending = false;
	/** It has leapt back: what comes next is an attack that covers the ground it made. */
	bool bFromDistance = false;
	/** Second phase: blows taken on the body in a row, and whether the next thing the boss does is step out. */
	int32 BodyBlows = 0;
	bool bEvadePending = false;
	/** Getting up into the next phase: until this time the boss neither acts nor can be hurt, and then it opens with its opener. */
	double PhaseIntroUntil = 0.0;
	bool bPhaseOpenerPending = false;
	/** It leapt back because its posture was worn: it waits at a distance before it comes back in. */
	bool bBreathing = false;
	double LastStruckTime = -1.e9;
	int32 AnswerCounts[3] = {};
	int32 AttackSerial = 0;
	int32 Phase = 1;
	double FightStartTime = 0.0;

	/**
	 * The series in progress. The attack it is at; the cut at which it may go on (negative: none, or
	 * already decided); whether the boss means to go on; the link already fixed for a lead-in; and how
	 * many blows the series has thrown.
	 */
	const UActionData* SeriesAttack = nullptr;
	float SeamTime = -1.f;
	bool bGoesOn = false;
	const FBossLink* PlannedLink = nullptr;
	int32 ChainLength = 0;
	/** What the opponent did with the boss's blows, newest last; and which attack the newest belongs to. */
	TArray<EHitOutcome, TInlineAllocator<4>> RecentBlows;
	int32 BlowSerial = INDEX_NONE;
	int32 CutCounts[4][2] = {};
	/** Fights restarted since the map began. */
	int32 NumRestarts = 0;
	/** Past this many seconds of the current attack with nothing new begun, the series is over and the boss is open. */
	float OpenAfter = 0.f;

	/** Last attacks started, newest last: no repeats, and the same series not three times in a few. */
	TArray<const UActionData*, TInlineAllocator<4>> RecentAttacks;

	/** Circling: which way (+1 right, -1 left) and until when. */
	float StrafeSide = 1.f;
	double StrafeUntil = 0.0;
	double NextStrafeDecision = 0.0;

	// --- The player's habits, read off its combat component (CombatDesign 9.4, "punishing habits").
	TWeakObjectPtr<UCombatComponent> WatchedTarget;
	TArray<double> GuardPressTimes;
	TArray<double> TargetAttackTimes;
	TArray<double> TargetDodgeTimes;
	double TargetGuardSince = -1.0;
	bool bTargetHealing = false;

	/** The blows of the attack in progress, in montage seconds. */
	TArray<float, TInlineAllocator<4>> StrikeTimes;
	TArray<float, TInlineAllocator<4>> StrikeEnds;
	double PerilousSignalUntil = 0.0;

	TMap<FName, float> AttackSeconds;
};
