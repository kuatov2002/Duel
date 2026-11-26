#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/CombatTypes.h"
#include "CombatantData.generated.h"

class UActionData;
class UAnimInstance;
class UAnimMontage;
class UCurveFloat;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class USkeletalMesh;
class UStaticMesh;

/** When and how often an AI may start one of its attacks (CombatDesign 9.4). */
USTRUCT(BlueprintType)
struct FBossAttackRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Attack")
	TObjectPtr<UActionData> Action;

	/** Centre-to-centre distance to the target at which the attack may start. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (Units = "cm"))
	float MinRange = 0.f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (Units = "cm"))
	float MaxRange = 400.f;

	/** The target must be within this angle of where the body faces. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (Units = "deg"))
	float MaxAngle = 60.f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0))
	float Weight = 1.f;

	/** 0: both phases; 1 or 2: that phase only. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, ClampMax = 2))
	int32 Phase = 0;

	/** Allowed in the opening seconds of a fight, when only simple attacks with long wind-ups come. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	bool bOpening = false;

	/** Covers distance fast: the answer to a player who heals or backs off. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	bool bCloser = false;

	/** Hurts a raised guard: the answer to a player who never lowers it. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	bool bGuardBreaker = false;

	/** Wind-up long or delayed: the answer to presses and dodges thrown out of habit. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	bool bDelayed = false;

	/** The quick blow that follows a blow the AI turned away, and nothing else: never picked by the clock. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	bool bCounter = false;
};

/**
 * One way a series may go on (DECISIONS, D59). The boss's attacks are single clips of its pack; where
 * the pack's author cut a clip to join the next one, the AI may start that next one, or let the
 * clip run out into its recovery. What it picks is the series the player has to read.
 */
USTRUCT(BlueprintType)
struct FBossLink
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Link")
	TObjectPtr<UActionData> From;

	UPROPERTY(EditAnywhere, Category = "Link")
	TObjectPtr<UActionData> To;

	/** Seconds into From at which To takes over: the author's cut. */
	UPROPERTY(EditAnywhere, Category = "Link", meta = (ClampMin = 0, Units = "s"))
	float At = 0.f;

	UPROPERTY(EditAnywhere, Category = "Link", meta = (ClampMin = 0))
	float Weight = 1.f;

	/** 0: both phases; 1 or 2: that phase only. */
	UPROPERTY(EditAnywhere, Category = "Link", meta = (ClampMin = 0, ClampMax = 2))
	int32 Phase = 0;

	/** Always taken: From is a lead-in that means nothing without what follows (a charge and its release). */
	UPROPERTY(EditAnywhere, Category = "Link")
	bool bCertain = false;

	/** Covers ground: the way on when the opponent has stepped out of reach. */
	UPROPERTY(EditAnywhere, Category = "Link")
	bool bChase = false;

	/** Goes through a raised guard or wears it down: the way on against an opponent who only blocks. */
	UPROPERTY(EditAnywhere, Category = "Link")
	bool bPress = false;
};

/**
 * Per-character combat numbers. Class defaults are the player's starting values from
 * Docs/CombatDesign.md, so a component with no asset assigned still behaves by the document.
 */
UCLASS(BlueprintType)
class DUEL_API UCombatantData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UCombatantData();

	// --- Body and weapon. Swapping the character is done here, not in code. ---

	UPROPERTY(EditAnywhere, Category = "Body")
	TObjectPtr<USkeletalMesh> BodyMesh;

	UPROPERTY(EditAnywhere, Category = "Body")
	TSubclassOf<UAnimInstance> AnimClass;

	/** Replace the mesh's materials slot by slot; empty keeps the mesh's own. This is how the boss gets its colour. */
	UPROPERTY(EditAnywhere, Category = "Body")
	TArray<TObjectPtr<UMaterialInterface>> BodyMaterials;

	/** Scale of the whole fighter: body, capsule and reach. */
	UPROPERTY(EditAnywhere, Category = "Body", meta = (ClampMin = 0.1))
	float BodyScale = 1.f;

	/** The sword, attached to WeaponSocket on the body. */
	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	TObjectPtr<UStaticMesh> WeaponMesh;

	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FName WeaponSocket = TEXT("Weapon");

	UPROPERTY(EditAnywhere, Category = "Body|Weapon", meta = (ClampMin = 0.1))
	float WeaponScale = 1.f;

	/** The pack's locomotion and guard clips, in the order the pack chains them (UDuelAnimInstance). */
	UPROPERTY(EditAnywhere, Category = "Body|Animation")
	FFighterAnimSet AnimSet;

	/** Played when this fighter is thrown back: its last blow was deflected. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	TObjectPtr<UActionData> RepelledAction;

	/** A blow into this fighter's plain block bounces the attacker's weapon back. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	bool bGuardBouncesBlades = false;

	/** The attacks an AI picks from. Empty for the player. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TArray<TObjectPtr<UActionData>> AttackSet;

	/** How an AI picks from its attacks. Empty: any of AttackSet, never the same twice. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TArray<FBossAttackRule> AttackRules;

	/** Clips with no blow of their own that lead into one: a charge, a hold. Attacks to the AI, not to the series rule. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TArray<TObjectPtr<UActionData>> LeadIns;

	/** How the AI's attacks join into series. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TArray<FBossLink> Links;

	/** The leap back out of the opponent's reach: the AI's other answer to pressure, and how it makes room for a lunge. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TObjectPtr<UActionData> StepBackAction;

	/** Steps out of the opponent's reach to the left and to the right, in that order: how an AI that no longer guards answers a blow. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TArray<TObjectPtr<UActionData>> Sidesteps;

	/** The attack every phase after the first opens with: one whose hard answer the player already knows (RESEARCH, 35). */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TObjectPtr<UActionData> PhaseOpener;

	/**
	 * The answer to a perilous thrust (CombatDesign 2.6): a dodge into it turns into this action,
	 * the pack's "parry and counter". Its first frames are invulnerable and its blow staggers.
	 */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TObjectPtr<UActionData> CounterAction;

	/** Played on this fighter while a perilous attack winds up: the red glow on the blade. */
	UPROPERTY(EditAnywhere, Category = "Feedback")
	TObjectPtr<UMaterialInterface> PerilousOverlay;

	UPROPERTY(EditAnywhere, Category = "Feedback")
	TObjectPtr<USoundBase> PerilousSound;

	/** Heal: no clip in the pack, so the heal shows by sound and light only (DECISIONS, D49). */
	UPROPERTY(EditAnywhere, Category = "Feedback")
	TObjectPtr<USoundBase> HealSound;

	UPROPERTY(EditAnywhere, Category = "Feedback")
	TObjectPtr<UNiagaraSystem> HealEffect;

	/** Sockets (or bones) along the blade, used by the weapon trace. */
	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FName WeaponBaseSocket = TEXT("WeaponBase");

	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FName WeaponMidSocket = TEXT("WeaponMid");

	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FName WeaponTipSocket = TEXT("WeaponTip");

	UPROPERTY(EditAnywhere, Category = "Body|Weapon", meta = (ClampMin = 1, Units = "cm"))
	float WeaponTraceRadius = 12.f;

	// --- Poses and reactions that are not actions: they never lock input. ---

	/** Played when a blow lands on this fighter's guard: the pack's "hit on block" clip. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> GuardHitMontage;

	/** Played when this fighter dies, and when it loses a life to a deathblow and gets up for the next one. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> LifeLostMontage;

	/** Played on a perfect or late deflect. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> DeflectMontage;

	/** Played when a hit lands. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> HitReactMontage;

	/** Played when this fighter's posture breaks. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> PostureBreakMontage;

	// --- Reactions to being hit (section 4). Unlike the montages above these are actions: they lock input. ---

	/** Light reaction. May carry four directional variants: hit from the front, back, left, right. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	TObjectPtr<UActionData> FlinchAction;

	/** Blows this fighter blocks count towards AutoDeflectAfterHits like blows that land. For a boss that guards between attacks. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	bool bBlockedBlowsCountForAutoDeflect = false;

	/** Reaction to a heavy hit. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	TObjectPtr<UActionData> KnockdownAction;

	/** Hits of at least this much damage knock down instead of flinching. */
	UPROPERTY(EditAnywhere, Category = "Reactions", meta = (ClampMin = 0))
	float KnockdownDamage = 30.f;

	/**
	 * After this many hits taken in a row the fighter deflects the next one by rule and gets its
	 * turn back (section 4, "turn taking"). 0 = never.
	 */
	UPROPERTY(EditAnywhere, Category = "Reactions", meta = (ClampMin = 0))
	int32 AutoDeflectAfterHits = 0;

	/** Hits further apart than this are not "in a row". */
	UPROPERTY(EditAnywhere, Category = "Reactions", meta = (ClampMin = 0, Units = "s"))
	float HitStreakResetSeconds = 2.f;

	// --- Lives and the deathblow (sections 2.8 and 9.5) ---

	/** Each life is a full health bar; a deathblow takes one. The boss has two: its two phases. */
	UPROPERTY(EditAnywhere, Category = "Deathblow", meta = (ClampMin = 1))
	int32 Lives = 1;

	/** Uses of the heal action per fight (section 2.9). */
	UPROPERTY(EditAnywhere, Category = "Health", meta = (ClampMin = 0))
	int32 HealCharges = 3;

	/**
	 * True: this fighter cannot be killed by damage. A broken posture or an empty health bar
	 * leaves it open for PostureBreakDuration, and only a deathblow in that time takes a life.
	 */
	UPROPERTY(EditAnywhere, Category = "Deathblow")
	bool bDiesOnlyByDeathblow = false;

	/** What this fighter plays when it delivers a deathblow. Invulnerable for the whole action. */
	UPROPERTY(EditAnywhere, Category = "Deathblow")
	TObjectPtr<UActionData> DeathblowAction;

	/** How close and how squarely this fighter must face an open enemy to deathblow it. */
	UPROPERTY(EditAnywhere, Category = "Deathblow", meta = (ClampMin = 0, Units = "cm"))
	float DeathblowRange = 300.f;

	UPROPERTY(EditAnywhere, Category = "Deathblow", meta = (ClampMin = 0, ClampMax = 360, Units = "deg"))
	float DeathblowArcDegrees = 90.f;

	/** Feedback when this fighter receives a deathblow. */
	UPROPERTY(EditAnywhere, Category = "Deathblow")
	FOutcomeFeedback DeathblowFeedback;

	/** Global slow motion on a deathblow: factor and real-time length. The one place global dilation is right. */
	UPROPERTY(EditAnywhere, Category = "Deathblow", meta = (ClampMin = 0.05, ClampMax = 1))
	float DeathblowSlowMotion = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Deathblow", meta = (ClampMin = 0, Units = "s"))
	float DeathblowSlowMotionSeconds = 0.4f;

	// --- Actions (sections 2 and 6) ---

	/** The action each input starts from a neutral state. Combos continue through UActionData::ComboNext. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TMap<EActionInput, TObjectPtr<UActionData>> Actions;

	/** A queued press older than this is dropped. Measured in real time. */
	UPROPERTY(EditAnywhere, Category = "Actions", meta = (ClampMin = 0, Units = "s"))
	float InputBufferSeconds = 0.4f;

	/** A queued dodge uses the stick as it is when the dodge starts, if it is tilted further than this. */
	UPROPERTY(EditAnywhere, Category = "Actions", meta = (ClampMin = 0, ClampMax = 1))
	float DodgeRedirectThreshold = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Vitals", meta = (ClampMin = 1))
	float MaxHealth = 100.f;

	UPROPERTY(EditAnywhere, Category = "Vitals", meta = (ClampMin = 1))
	float MaxPosture = 100.f;

	// --- Deflect (section 2.4). All windows are measured from the guard press. ---

	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 0, Units = "s"))
	float PerfectWindow = 0.150f;

	/** End of the late window, measured from the press (not from the end of the perfect window). */
	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 0, Units = "s"))
	float LateWindowEnd = 0.230f;

	/** A press sooner than this after the previous one counts as spam. */
	UPROPERTY(EditAnywhere, Category = "Deflect|Spam", meta = (ClampMin = 0, Units = "s"))
	float SpamRepeatInterval = 0.5f;

	/** Perfect window lost per spam press: 3 frames @60. */
	UPROPERTY(EditAnywhere, Category = "Deflect|Spam", meta = (ClampMin = 0, Units = "s"))
	float SpamPenaltyPerPress = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Deflect|Spam", meta = (ClampMin = 0, Units = "s"))
	float MinPerfectWindow = 0.05f;

	/**
	 * End of the late window lost per spam press. The late window never ends before the
	 * perfect one, so heavy spam leaves only a short perfect window and a plain guard.
	 */
	UPROPERTY(EditAnywhere, Category = "Deflect|Spam", meta = (ClampMin = 0, Units = "s"))
	float SpamLatePenaltyPerPress = 0.09f;

	/** Full frontal sector in which guard and deflect work. */
	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 0, ClampMax = 360, Units = "deg"))
	float GuardArcDegrees = 140.f;

	/** A tap is a deflect window and then a guard that stays up this long after the press (REFERENCE_SPEC, A). */
	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 0, Units = "s"))
	float TapGuardSeconds = 0.6f;

	/** A deflect this soon after the previous one costs the attacker more posture (REFERENCE_SPEC, D). */
	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 0, Units = "s"))
	float DeflectChainSeconds = 1.f;

	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 1))
	float DeflectChainMultiplier = 1.25f;

	/** Fraction of damage that leaks through a plain guard. */
	UPROPERTY(EditAnywhere, Category = "Deflect", meta = (ClampMin = 0, ClampMax = 1))
	float GuardChipFraction = 0.f;

	// --- Posture (section 3) ---

	UPROPERTY(EditAnywhere, Category = "Posture|Taken")
	float PostureOnPerfectDeflect = 3.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Taken")
	float PostureOnLateDeflect = 8.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Taken")
	float PostureOnGuard = 22.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Taken")
	float PostureOnGuardHeavy = 45.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Taken")
	float PostureOnHit = 10.f;

	/** Posture this character deals back to the attacker by deflecting. */
	UPROPERTY(EditAnywhere, Category = "Posture|Dealt")
	float AttackerPostureOnPerfectDeflect = 8.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Dealt")
	float AttackerPostureOnLateDeflect = 4.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Regen", meta = (ClampMin = 0, Units = "s"))
	float PostureRegenDelay = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Posture|Regen", meta = (ClampMin = 0))
	float PostureRegenPerSecond = 15.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Regen", meta = (ClampMin = 0))
	float GuardRegenMultiplier = 2.f;

	UPROPERTY(EditAnywhere, Category = "Posture|Regen")
	bool bRegenWhileAttacking = true;

	/** Regen multiplier by health fraction (0..1). Null = always 1. */
	UPROPERTY(EditAnywhere, Category = "Posture|Regen")
	TObjectPtr<UCurveFloat> RegenByHealthFraction;

	/** How long the character is helpless after posture breaks. */
	UPROPERTY(EditAnywhere, Category = "Posture|Break", meta = (ClampMin = 0, Units = "s"))
	float PostureBreakDuration = 1.2f;

	/** Posture left after recovering from a break, as a fraction of max. */
	UPROPERTY(EditAnywhere, Category = "Posture|Break", meta = (ClampMin = 0, ClampMax = 1))
	float PostureAfterBreakFraction = 0.5f;

	// --- Feedback (section 8) ---

	UPROPERTY(EditAnywhere, Category = "Feedback")
	TMap<EHitOutcome, FOutcomeFeedback> Feedback;

	/** Replaces the outcome feedback when the hit also broke this character's posture. */
	UPROPERTY(EditAnywhere, Category = "Feedback")
	FOutcomeFeedback PostureBreakFeedback;
};
