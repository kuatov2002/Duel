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
class USkeletalMesh;
class UStaticMesh;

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

	/** Upper-body pose held whenever no other montage plays: sword at the ready. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> StanceMontage;

	/** The bones the procedural flick and recoil turn, parents first (UDuelReactionComponent). */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TArray<FReactionBone> ReactionBones;

	/**
	 * The bone that turns to lay this fighter's blade on the blade it stops (the shoulder of a
	 * one-handed grip, the upper spine of a two-handed one). Must be one of ReactionBones.
	 */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	FName BladeMeetBone;

	/** The most BladeMeetBone may turn: an arm reaches further round than a torso. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float BladeMeetMaxDegrees = 140.f;

	/** Played when this fighter is thrown back: its last blow was deflected. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	TObjectPtr<UActionData> RepelledAction;

	/** A blow into this fighter's plain block bounces the attacker's weapon back. */
	UPROPERTY(EditAnywhere, Category = "Reactions")
	bool bGuardBouncesBlades = false;

	/** The attacks an AI picks from. Empty for the player. */
	UPROPERTY(EditAnywhere, Category = "Actions")
	TArray<TObjectPtr<UActionData>> AttackSet;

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

	/** Held on its first frame while guarding. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> GuardMontage;

	/** Played on a perfect or late deflect. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> DeflectMontage;

	/** Played when a hit lands. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> HitReactMontage;

	/** Take-off and landing of a jump. The time in the air is a looping pose in the Anim Blueprint. */
	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> JumpStartMontage;

	UPROPERTY(EditAnywhere, Category = "Body|Reactions")
	TObjectPtr<UAnimMontage> JumpLandMontage;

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
