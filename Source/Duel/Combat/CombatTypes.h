#pragma once

#include "CoreMinimal.h"
#include "CombatTypes.generated.h"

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
	Sweep   // cannot be guarded or deflected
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

	/** Flash at the point of contact. Outcomes must differ by colour and by size (colour-blind safe). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback")
	FLinearColor FlashColor = FLinearColor::White;

	/** Flash radius in cm. 0 = no flash. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feedback", meta = (ClampMin = 0, Units = "cm"))
	float FlashSize = 0.f;
};
