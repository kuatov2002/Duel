#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DuelPlayerCharacter.generated.h"

class UCameraComponent;
class UCombatComponent;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

/** The player. Greybox stage: a capsule with a nose so the facing is readable. */
UCLASS()
class DUEL_API ADuelPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADuelPlayerCharacter();

	UCombatComponent* GetCombat() const { return Combat; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void GuardPressed();
	void GuardReleased();
	void HandleCombatReset();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCombatComponent> Combat;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> NoseMesh;

	FTransform SpawnTransform;
};
