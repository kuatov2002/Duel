#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/CombatTypes.h"
#include "GreyboxBoss.generated.h"

class UBoxComponent;
class UCombatComponent;
class UStaticMeshComponent;

UENUM()
enum class EGreyboxPhase : uint8
{
	Idle,
	Telegraph,
	Active,
	Recovery
};

/**
 * Greybox opponent: a cube with one attack on a fixed loop. The wind-up is the cube leaning
 * back, the strike is it snapping forward. Throwaway body, but it hits through the real
 * FAttackData -> ResolveIncomingHit path, so the deflect core is tuned on final code.
 */
UCLASS()
class DUEL_API AGreyboxBoss : public AActor
{
	GENERATED_BODY()

public:
	AGreyboxBoss();

	virtual void Tick(float DeltaTime) override;

	UCombatComponent* GetCombat() const { return Combat; }
	EGreyboxPhase GetPhase() const { return Phase; }
	/** Seconds until the strike lands, or a negative value when no strike is coming. */
	float GetTimeToImpact() const;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float IdleTime = 1.2f;

	/** Wind-up. Section 9.2: reaction time plus a difficulty buffer. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float TelegraphTime = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float ActiveTime = 0.1f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float RecoveryTime = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, Units = "cm"))
	float AttackRange = 300.f;

	/** Full width of the strike sector. */
	UPROPERTY(EditAnywhere, Category = "Attack", meta = (ClampMin = 0, ClampMax = 360, Units = "deg"))
	float AttackArcDegrees = 120.f;

	UPROPERTY(EditAnywhere, Category = "Attack")
	FAttackData Attack;

	/** Turn rate while idle and winding up, in degrees per second. */
	UPROPERTY(EditAnywhere, Category = "Tracking")
	float TrackingRate = 360.f;

	/** Tracking drops to this for the last TrackingLockTime of the wind-up. */
	UPROPERTY(EditAnywhere, Category = "Tracking")
	float LateTrackingRate = 60.f;

	UPROPERTY(EditAnywhere, Category = "Tracking", meta = (ClampMin = 0, Units = "s"))
	float TrackingLockTime = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Tracking")
	float RecoveryTrackingRate = 90.f;

protected:
	virtual void BeginPlay() override;

private:
	float PhaseDuration(EGreyboxPhase InPhase) const;
	void EnterPhase(EGreyboxPhase NewPhase);
	void StrikeTargetsInRange(double HitTime);
	void TrackTarget(float DeltaTime);
	void UpdatePose();
	void HandleCombatReset();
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
	float PhaseTime = 0.f;

	/** One swing, one hit per target. */
	TSet<TWeakObjectPtr<AActor>> HitThisSwing;

	FTransform SpawnTransform;
};
