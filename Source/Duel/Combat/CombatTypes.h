#pragma once

#include "CoreMinimal.h"
#include "CombatTypes.generated.h"

class UAnimSequenceBase;
class UAnimationAsset;

class UNiagaraSystem;
class UParticleSystem;
class USoundBase;

/** Result of one incoming hit, in the order ResolveIncomingHit checks them. */
UENUM(BlueprintType)
enum class EHitOutcome : uint8
{
	Avoided,        // i-frames, or the target was already dead
	PerfectDeflect,
	LateDeflect,
	Guard,
	Hit
};

/** The kinds of things a player can ask for. One row and one column of the cancel table each. */
UENUM(BlueprintType)
enum class EActionInput : uint8
{
	Attack,
	Guard,
	Dodge,
	Jump,
	Heal
};

UENUM(BlueprintType)
enum class EPerilousType : uint8
{
	None,
	Thrust, // cannot be guarded; deflect still works as the fallback answer
	Sweep,  // low: cannot be guarded or deflected; a fighter in the air is over it
	Crush   // too heavy to guard or deflect, and it comes from above: only stepping out of its line answers it
};

/** Everything the defender needs to know about a hit. Passed by value, no UDamageType. */
USTRUCT(BlueprintType)
struct FAttackData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	FName AttackId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Damage = 15.f;

	/** Heavy hits cost the defender extra posture when guarded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bHeavy = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bCanGuard = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bCanDeflect = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	EPerilousType PerilousType = EPerilousType::None;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> Instigator;

	/**
	 * World game time of contact. The hit detector fills this with sub-frame precision
	 * so the outcome does not depend on where the frame boundary fell. Negative = now.
	 */
	double HitTime = -1.0;

	/** World point where the weapon touched the hurtbox, for the flash and sparks. Zero = not known. */
	FVector ContactPoint = FVector::ZeroVector;

	/** The attacker's blade at contact, in world space, and how fast its point was moving. Zero = not known. */
	FVector BladeBase = FVector::ZeroVector;
	FVector BladeTip = FVector::ZeroVector;
	FVector TipVelocity = FVector::ZeroVector;

	/** The last damage window of its action: deflecting it throws the attacker back (REFERENCE_SPEC, C). */
	bool bLastOfSeries = false;

	/** Where the attacker's montage was at contact. The frame ends later; hitstop shows this moment. Negative = not known. */
	float MontageTime = -1.f;
};

USTRUCT(BlueprintType)
struct FHitResolution
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	EHitOutcome Outcome = EHitOutcome::Hit;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FName AttackId;

	/** False when the defender had not pressed guard anywhere near this hit. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bHadPress = false;

	/** Press time minus hit time, in ms. Negative = pressed before contact. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float PressOffsetMs = 0.f;

	/** Perfect window the relevant press had after the spam penalty, in ms. For telemetry. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float PerfectWindowMs = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float DamageDealt = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bPostureBroken = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bKilled = false;

	/** The defender deflected by rule, not by timing: it had taken its limit of hits in a row. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bAutoDeflected = false;

	double HitTime = 0.0;
};

/** How one outcome feels. Lives in the defender's data: being hit differs per character. */
USTRUCT(BlueprintType)
struct FOutcomeFeedback
{
	GENERATED_BODY()

	/** Real-time seconds both fighters are frozen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0, Units = "s"))
	float Hitstop = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0))
	float ShakeScale = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback")
	TObjectPtr<USoundBase> Sound;

	/** Particle effect at the point of contact, e.g. sparks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback")
	TObjectPtr<UParticleSystem> Particles;

	/** Sparks of steel on steel, and how long the emitter runs before it is cut off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback")
	TObjectPtr<UNiagaraSystem> Sparks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0, Units = "s"))
	float SparkSeconds = 0.1f;

	/** Size of the particle effect: a big sheaf for a perfect deflect, a small spark for a block. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0))
	float ParticleScale = 1.f;

	/** Flash at the point of contact. Outcomes must differ by colour and by size (colour-blind safe). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback")
	FLinearColor FlashColor = FLinearColor::White;

	/** Flash radius in cm. 0 = no flash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0, Units = "cm"))
	float FlashSize = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0))
	float Volume = 1.f;

	/** Pitch before the random 5% either way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0.1))
	float Pitch = 1.f;

	/** Pad rumble, 0 to 1, and how long it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0, ClampMax = 1))
	float Rumble = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0, Units = "s"))
	float RumbleSeconds = 0.08f;
};

/**
 * Clips for moving in one of several directions, evenly spaced clockwise from straight ahead:
 * 8 = F, FR, R, BR, B, BL, L, FL; 4 = F, R, B, L. Empty entries are skipped.
 */
USTRUCT(BlueprintType)
struct FDirectionalClips
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Animation")
	TArray<TObjectPtr<UAnimSequenceBase>> Clips;

	/** The clip for a direction in degrees (0 ahead, 90 right), or null. */
	UAnimSequenceBase* Pick(float DirectionDegrees) const;
};

/**
 * A fighter's locomotion and guard, all from its own pack, chained the way the pack names them:
 * start -> loop -> stop, guard start -> guard loop -> guard end, jump start -> loop -> land.
 * UDuelAnimInstance walks these chains; the clips carry root motion and move the capsule.
 */
USTRUCT(BlueprintType)
struct FFighterAnimSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Animation")
	TObjectPtr<UAnimSequenceBase> Idle;

	/** Free movement (not locked on, not guarding): the body turns to the stick and runs forward. */
	UPROPERTY(EditAnywhere, Category = "Animation|Run")
	TObjectPtr<UAnimationAsset> RunLoop;

	UPROPERTY(EditAnywhere, Category = "Animation|Run")
	TObjectPtr<UAnimSequenceBase> RunStart;

	UPROPERTY(EditAnywhere, Category = "Animation|Run")
	TObjectPtr<UAnimSequenceBase> RunStop;

	/** Locked on: the body faces the opponent and walks in any direction. A direction blend space. */
	UPROPERTY(EditAnywhere, Category = "Animation|Strafe")
	TObjectPtr<UAnimationAsset> StrafeLoop;

	UPROPERTY(EditAnywhere, Category = "Animation|Strafe")
	FDirectionalClips StrafeStarts;

	UPROPERTY(EditAnywhere, Category = "Animation|Strafe")
	FDirectionalClips StrafeStops;

	UPROPERTY(EditAnywhere, Category = "Animation|Guard")
	TObjectPtr<UAnimSequenceBase> GuardStart;

	UPROPERTY(EditAnywhere, Category = "Animation|Guard")
	TObjectPtr<UAnimSequenceBase> GuardLoop;

	UPROPERTY(EditAnywhere, Category = "Animation|Guard")
	TObjectPtr<UAnimSequenceBase> GuardEnd;

	/** Walking behind a raised guard. A direction blend space; empty = the guard stands still. */
	UPROPERTY(EditAnywhere, Category = "Animation|Guard")
	TObjectPtr<UAnimationAsset> GuardMoveLoop;

	UPROPERTY(EditAnywhere, Category = "Animation|Guard")
	FDirectionalClips GuardMoveStarts;

	UPROPERTY(EditAnywhere, Category = "Animation|Guard")
	FDirectionalClips GuardMoveStops;

	UPROPERTY(EditAnywhere, Category = "Animation|Air")
	TObjectPtr<UAnimSequenceBase> JumpStart;

	UPROPERTY(EditAnywhere, Category = "Animation|Air")
	TObjectPtr<UAnimSequenceBase> JumpLoop;

	UPROPERTY(EditAnywhere, Category = "Animation|Air")
	TObjectPtr<UAnimSequenceBase> JumpLand;

	/**
	 * Seconds into GuardStart at which the guard begins: the clip's still lead-in before the blade
	 * moves is skipped, so the guard shows within two frames of the press (the task, section 3).
	 */
	UPROPERTY(EditAnywhere, Category = "Animation|Guard", meta = (ClampMin = 0, Units = "s"))
	float GuardStartOffset = 0.f;

	/** Play rate of the guard start: the pack's clip may be raised a little faster for a quicker guard (at most 1.25). */
	UPROPERTY(EditAnywhere, Category = "Animation|Guard", meta = (ClampMin = 1, ClampMax = 1.25))
	float GuardStartRate = 1.f;

	/** Cross-fade into the guard: short, the guard must show at once (REFERENCE_SPEC, A). */
	UPROPERTY(EditAnywhere, Category = "Animation|Guard", meta = (ClampMin = 0, Units = "s"))
	float GuardBlendIn = 0.05f;

	/**
	 * Scale on the travel of the locomotion clips (not of actions). Where a pack's walk carries the body
	 * further than its feet step, the capsule follows the feet instead of the root (DECISIONS, D53).
	 */
	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = 0.5, ClampMax = 1.5))
	float LocomotionTravelScale = 1.f;

	/** Cross-fade between the other links of the chains. */
	UPROPERTY(EditAnywhere, Category = "Animation", meta = (ClampMin = 0, Units = "s"))
	float BlendTime = 0.15f;
};

/**
 * One contact between two fighters, as both of them receive it in the same frame
 * (UCombatComponent::ReceiveContact). Hitstop, sparks, sound, shake, rumble, weapon recoil and
 * the HUD all react to this and to nothing else.
 */
struct FDeflectEvent
{
	TWeakObjectPtr<AActor> Attacker;
	TWeakObjectPtr<AActor> Defender;

	EHitOutcome Grade = EHitOutcome::Hit;
	/** None for a blow. "PostureBreak" or "Deathblow" for the two big moments, which have no blade. */
	FName Moment;

	FVector ContactPoint = FVector::ZeroVector;
	/** From the defender towards the attacker. */
	FVector Normal = FVector::ZeroVector;
	FVector AttackerBladeBase = FVector::ZeroVector;
	FVector AttackerBladeTip = FVector::ZeroVector;
	FVector AttackerTipVelocity = FVector::ZeroVector;
	float AttackerMontageTime = -1.f;
	double Time = 0.0;

	bool bLastOfSeries = false;
	bool bAutoDeflected = false;
	/** The defender's block throws blades back (the boss's does, the player's does not). */
	bool bGuardBouncesBlade = false;

	/** The row of the defender's feedback table for this outcome. */
	FOutcomeFeedback Feedback;
};
