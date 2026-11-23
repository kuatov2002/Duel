#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/CombatTypes.h"
#include "DuelPlayerCharacter.generated.h"

class UCameraComponent;
class UCombatComponent;
class ULockOnComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UWeaponTraceComponent;
struct FInputActionValue;

/**
 * The player. Its body, animation class and weapon come from its UCombatantData, so replacing
 * the placeholder mannequin is an asset change. Input only forwards requests to the combat component.
 */
UCLASS()
class DUEL_API ADuelPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADuelPlayerCharacter();

	UCombatComponent* GetCombat() const { return Combat; }
	UWeaponTraceComponent* GetWeaponTrace() const { return WeaponTrace; }
	ULockOnComponent* GetLockOn() const { return LockOn; }
	USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	UCameraComponent* GetCamera() const { return Camera; }

	virtual void Tick(float DeltaTime) override;

	virtual void Landed(const FHitResult& Hit) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void OnJumped_Implementation() override;

private:
	void Move(const FInputActionValue& Value);
	void StopMoving(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Request(EActionInput Input);
	void ToggleLockOn();
	void HandleCombatReset();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCombatComponent> Combat;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UWeaponTraceComponent> WeaponTrace;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<ULockOnComponent> LockOn;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	FTransform SpawnTransform;
	/** Game time until which the stick is ignored after touching down. */
	double LandingLockUntil = 0.0;
	float BaseFieldOfView = 90.f;
};
