#pragma once

#include "CoreMinimal.h"
#include "Game/DuelFighter.h"
#include "DuelBossCharacter.generated.h"

/**
 * The boss: the same fighter as the player (same skeleton, same combat component, same weapon
 * trace), built from its own data asset: bigger, another colour, a two-handed sword.
 */
UCLASS()
class DUEL_API ADuelBossCharacter : public ADuelFighter
{
	GENERATED_BODY()

public:
	ADuelBossCharacter();

	virtual void Tick(float DeltaTime) override;

	/** The fighter the boss is fighting: the nearest living one. */
	AActor* FindTarget() const;
	virtual AActor* GetAttackTarget() const override { return FindTarget(); }

	/** Degrees per second the boss turns to its target when no action says otherwise. */
	UPROPERTY(EditAnywhere, Category = "Boss")
	float IdleTurnRate = 360.f;

protected:
	virtual void BeginPlay() override;
	virtual UCombatantData* LoadDefaultData() const override;

private:
	/** A plain shape on the shoulder: the boss must read as the boss in silhouette alone. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Pauldron;

	FTransform SpawnTransform;
};
