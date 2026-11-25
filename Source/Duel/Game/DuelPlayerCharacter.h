#pragma once

#include "CoreMinimal.h"
#include "Game/DuelFighter.h"
#include "Combat/CombatTypes.h"
#include "DuelPlayerCharacter.generated.h"

class UCameraComponent;
class ULockOnComponent;
class USpringArmComponent;
struct FInputActionValue;

/**
 * The player. Its body, animation class and weapon come from its UCombatantData, so replacing
 * the placeholder mannequin is an asset change. Input only forwards requests to the combat component.
 */
UCLASS()
class DUEL_API ADuelPlayerCharacter : public ADuelFighter
{
	GENERATED_BODY()

public:
	ADuelPlayerCharacter();

	ULockOnComponent* GetLockOn() const { return LockOn; }
	USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	UCameraComponent* GetCamera() const { return Camera; }

	virtual void Tick(float DeltaTime) override;

	/** The locked target, or without a lock the nearest fighter in a cone around where the player steers. */
	virtual AActor* GetAttackTarget() const override;

	virtual bool IsMovingFree() const override;

protected:
	virtual void BeginPlay() override;
	virtual UCombatantData* LoadDefaultData() const override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

private:
	void Move(const FInputActionValue& Value);
	void StopMoving(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Request(EActionInput Input);
	void ToggleLockOn();
	void HandleCombatReset();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<ULockOnComponent> LockOn;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	/** A dodge pressed into a perilous thrust becomes the counter (CombatDesign 2.6). True if it did. */
	bool TryCounter();
	void HandleActionStarted(const class UActionData* Action);

	FTransform SpawnTransform;
	float BaseFieldOfView = 90.f;
	/** The stick as a world direction; zero when it is at rest. */
	FVector MoveWorld = FVector::ZeroVector;
};
