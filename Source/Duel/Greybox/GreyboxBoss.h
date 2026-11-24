#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Bot/BossTelegraph.h"
#include "Combat/CombatTypes.h"
#include "GreyboxBoss.generated.h"

class UBoxComponent;
class UCombatComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UENUM()
enum class EGreyboxPhase : uint8
{
	Idle,
	Attacking, // wind-ups and strikes of one attack, up to the end of its last active window
	Recovery
};

/** One attack of the cube: a list of strike moments on a timeline that starts with the wind-up. */
USTRUCT()
struct FGreyboxAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Attack")
	FName Id;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0))
	float Weight = 1.f;

	/** Seconds from the start of the attack, ascending. The first one is the telegraph length. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	TArray<float> StrikeTimes;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float Recovery = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Attack")
	FAttackData Hit;

	/** Pose the cube leans into before a strike. Each attack needs its own silhouette. */
	UPROPERTY(EditAnywhere, Category = "Pose")
	FRotator WindUpPose = FRotator(25.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, Category = "Pose")
	FRotator StrikePose = FRotator(-40.f, 0.f, 0.f);

	/** Mirror the roll of the poses on every other strike, like alternating slashes. */
	UPROPERTY(EditAnywhere, Category = "Pose")
	bool bAlternateSides = false;
};

/**
 * Greybox opponent: a cube that picks between a few attacks on a loop. A wind-up is the cube
 * leaning, a strike is it snapping the other way. Throwaway body, but it hits through the real
 * FAttackData -> ResolveIncomingHit path, so the deflect core is tuned on final code.
 */
UCLASS()
class DUEL_API AGreyboxBoss : public AActor, public IBossTelegraphSource
{
	GENERATED_BODY()

public:
	AGreyboxBoss();

	virtual void Tick(float DeltaTime) override;
	virtual void GetTelegraph(FBossTelegraph& Out) const override;

	UCombatComponent* GetCombat() const { return Combat; }
	/** How far the visual cube is knocked off its place right now, in cm. */
	float GetJoltDistance() const;
	EGreyboxPhase GetPhase() const { return Phase; }

	/** Seconds until the next strike of the current attack lands, or negative when none is coming. */
	float GetTimeToImpact() const;

	/** The attack in progress (wind-up, strikes or recovery), or null while idle. */
	const FGreyboxAttack* GetCurrentAttack() const { return CurrentAttack(); }
	/** Index into the current attack's StrikeTimes of the strike that comes next. */
	int32 GetNextStrikeIndex() const { return NextStrike; }
	/** Seconds since the current attack's wind-up began. Only meaningful while Attacking. */
	float GetAttackElapsed() const { return PhaseTime; }

	/** Number of attacks started so far. Identifies one attack instance to an observer. */
	int32 GetAttackSerial() const { return AttackSerial; }

	/** Number of strikes thrown so far. Lets an observer tell one strike of a series from the next. */
	int32 GetStrikeSerial() const { return StrikeSerial; }

	UPROPERTY(EditAnywhere, Category = "Attack")
	TArray<FGreyboxAttack> Attacks;

	/** Pause between attacks is picked from this range (section 9.4, phase 1 aggression). */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeMin = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeMax = 1.5f;

	/** Pause between attacks after the first deathblow (section 9.4, phase 2 aggression). */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float PhaseTwoIdleTimeMin = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float PhaseTwoIdleTimeMax = 1.0f;

	/** Extra recovery when the last strike of an attack is perfectly deflected: the boss's only stagger from defence. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float DeflectStaggerTime = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0.01, Units = "s"))
	float ActiveTime = 0.1f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "cm"))
	float AttackRange = 300.f;

	/** Full width of the strike sector. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, ClampMax = 360, Units = "deg"))
	float AttackArcDegrees = 120.f;

	/** Overrides the random pick and combat.BossAttackForce. Used by tests. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	FName ForcedAttackId;

	/** 0 = different every run. -BotSeed on the command line overrides it. */
	UPROPERTY(EditAnywhere, Category = "Attack")
	int32 RandomSeed = 0;

	/** Turn rate while idle and during the first wind-up, in degrees per second. */
	UPROPERTY(EditAnywhere, Category = "Tracking")
	float TrackingRate = 360.f;

	/** Rate for the last TrackingLockTime before a strike and between strikes of a series. */
	UPROPERTY(EditAnywhere, Category = "Tracking")
	float LateTrackingRate = 60.f;

	UPROPERTY(EditAnywhere, Category = "Tracking", meta = (ClampMin = 0, Units = "s"))
	float TrackingLockTime = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Tracking")
	float RecoveryTrackingRate = 90.f;

protected:
	virtual void BeginPlay() override;

private:
	const FGreyboxAttack* CurrentAttack() const;
	bool IsStrikeActive() const;
	void EnterIdle();
	void BeginAttack();
	void BeginStrike(float Overshoot);
	int32 PickAttack();
	void StrikeTargetsInRange(double HitTime);
	void TrackTarget(float DeltaTime);
	void UpdatePose();
	void HandleCombatReset();
	void HandleLifeLost();
	void HandleHitTaken(const FHitResolution& Resolution);
	float RecoveryDuration() const;
	AActor* FindTarget() const;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCombatComponent> Combat;

	/** Upright collision. The visual cube leans a long way and must not shove the player or the camera. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UBoxComponent> Body;

	/** At ground level so the cube tips over its base. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> TiltPivot;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	EGreyboxPhase Phase = EGreyboxPhase::Idle;
	/** Seconds since the current phase began; for Attacking, since the attack began. */
	float PhaseTime = 0.f;
	float IdleTime = 0.f;

	int32 AttackIndex = INDEX_NONE;
	/** Index into StrikeTimes of the next strike to throw. */
	int32 NextStrike = 0;
	int32 StrikeSerial = 0;
	int32 AttackSerial = 0;

	int32 LastAttackIndex = INDEX_NONE;
	int32 SameAttackStreak = 0;
	FRandomStream Random;
	bool bTargetWasBroken = false;
	bool bPunishPending = false;
	/** Set when the boss deflected by the turn-taking rule: it answers with an attack at once. */
	bool bCounterPending = false;
	bool bPhaseTwo = false;
	float ExtraRecovery = 0.f;

	/** Knock-back of the visual cube after a blow, in the cube's own frame, and seconds since that blow. */
	FVector JoltOffset = FVector::ZeroVector;
	float JoltTime = 1.e9f;
	bool bJoltFlash = false;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	/** One swing, one hit per target. */
	TSet<TWeakObjectPtr<AActor>> HitThisSwing;

	FTransform SpawnTransform;
};
