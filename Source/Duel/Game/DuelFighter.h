#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DuelFighter.generated.h"

class UActionData;
class UCombatComponent;
class UMotionWarpingComponent;
class UCombatantData;
class UContactFeedbackComponent;
class UStaticMeshComponent;
class UWeaponTraceComponent;

/**
 * What the player and the boss have in common: a body, a sword in the hand, the combat
 * component and the weapon trace. All of it is set up from the fighter's UCombatantData, so
 * the two differ by a data asset, not by code.
 */
UCLASS(Abstract)
class DUEL_API ADuelFighter : public ACharacter
{
	GENERATED_BODY()

public:
	ADuelFighter();

	UCombatComponent* GetCombat() const { return Combat; }
	UWeaponTraceComponent* GetWeaponTrace() const { return WeaponTrace; }
	UStaticMeshComponent* GetWeaponMesh() const { return WeaponMesh; }

	virtual void Tick(float DeltaTime) override;
	/** The landing clip stands still: the capsule stops with it instead of sliding on. */
	virtual void Landed(const FHitResult& Hit) override;

	/** Who an attack started now would be aimed at, or null: the fighter then strikes where it faces. */
	virtual AActor* GetAttackTarget() const { return nullptr; }

	/**
	 * True: the body turns to where it goes and runs forward. False: it faces its opponent and
	 * strafes. Picks which of the pack's locomotion chains plays (UDuelAnimInstance).
	 */
	virtual bool IsMovingFree() const { return false; }

protected:
	virtual void BeginPlay() override;

	/** Turns the body towards a world direction at a limited rate. */
	void TurnTowards(const FVector& Direction, float DegreesPerSecond, float DeltaTime);

	/** The data asset this fighter is built from when none is set on its combat component. */
	virtual UCombatantData* LoadDefaultData() const PURE_VIRTUAL(ADuelFighter::LoadDefaultData, return nullptr;);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCombatComponent> Combat;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UWeaponTraceComponent> WeaponTrace;

	/** What blades hit: the body's own width. The root capsule is wider and only keeps bodies apart. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<class UCapsuleComponent> Hurtbox;

	static constexpr float PushRadius = 60.f;

	/** The sword. Visual only: hits come from the trace along the blade sockets. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	/**
	 * Closes the distance to the target while an attack winds up (REFERENCE_SPEC, H). The
	 * engine's Motion Warping stretches the clip's own root motion inside the window marked on
	 * the montage; nothing pushes the capsule from code.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UMotionWarpingComponent> MotionWarping;

	/** Sparks, sound, shake and rumble of every contact this fighter is part of. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UContactFeedbackComponent> ContactFeedback;

private:
	void AimAttack(const UActionData* Action);
	/** Plays one of the data's whole-body montages outside the action system (death, losing a life). */
	void PlayBodyMontage(class UAnimMontage* Montage);
	FTimerHandle DeathblowTimer;
	bool bDeathblowReactionPending = false;
};
