#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/CombatTypes.h"
#include "CombatantData.generated.h"

class UActionData;
class UAnimInstance;
class UCurveFloat;
class USkeletalMesh;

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

	/** Socket or bone the weapon is held in. */
	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FName WeaponSocket = TEXT("hand_r");

	/** Blade start and end in the socket's space, cm. */
	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FVector BladeBase = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Body|Weapon")
	FVector BladeTip = FVector(0.f, 0.f, 90.f);

	UPROPERTY(EditAnywhere, Category = "Body|Weapon", meta = (ClampMin = 1, Units = "cm"))
	float WeaponTraceRadius = 12.f;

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
