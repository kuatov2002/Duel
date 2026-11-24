#pragma once

#include "CoreMinimal.h"
#include "Bot/BossTelegraph.h"
#include "Game/DuelFighter.h"
#include "DuelBossCharacter.generated.h"

class UActionData;
struct FHitResolution;

/**
 * The boss: the same fighter as the player (same skeleton, same combat component, same weapon
 * trace), built from its own data asset: bigger, another colour, a two-handed sword.
 *
 * Its brain is a loop, not a tree: stand on guard facing the opponent, walk in if it is far,
 * and when the pause runs out start one attack of the data asset's AttackSet. Everything about
 * an attack (wind-up, blows, tracking, super armor, recovery) is in the attack's montage.
 */
UCLASS()
class DUEL_API ADuelBossCharacter : public ADuelFighter, public IBossTelegraphSource
{
	GENERATED_BODY()

public:
	ADuelBossCharacter();

	virtual void Tick(float DeltaTime) override;
	virtual void GetTelegraph(FBossTelegraph& Out) const override;

	/** The fighter the boss is fighting: the nearest living one. */
	AActor* FindTarget() const;
	virtual AActor* GetAttackTarget() const override { return FindTarget(); }

	/** Degrees per second the boss turns to its target when no action says otherwise. */
	UPROPERTY(EditAnywhere, Category = "Boss")
	float IdleTurnRate = 360.f;

	/** Pause between attacks is picked from this range (CombatDesign 9.4). */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeMin = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeMax = 1.5f;

	/** Pause before the answer to a blow the boss deflected by rule, and before punishing a broken guard. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "s"))
	float CounterDelay = 0.15f;

	/** An attack starts from this far or closer (centre to centre); from further away the boss walks in. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "cm"))
	float AttackDistance = 380.f;

	/** The pace of the walk clip at this body's size: any other speed would slide the feet. */
	UPROPERTY(EditAnywhere, Category = "Boss", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkSpeed = 360.f;

	/** The boss starts no attacks of its own and only answers a blow it deflected: for captures and tests of the player's blows (-BossPassive). */
	UPROPERTY(EditAnywhere, Category = "Boss")
	bool bPassive = false;

	/** 0 = different every run. -BotSeed on the command line overrides it. */
	UPROPERTY(EditAnywhere, Category = "Boss")
	int32 RandomSeed = 0;

protected:
	virtual void BeginPlay() override;
	virtual UCombatantData* LoadDefaultData() const override;

private:
	const UActionData* PickAttack();
	void StartAttack(const UActionData* Attack);
	void HandleHitTaken(const FHitResolution& Resolution);
	void RestartPause();

	/** A plain shape on the shoulder: the boss must read as the boss in silhouette alone. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Pauldron;

	FTransform SpawnTransform;
	FRandomStream Random;

	/** Seconds left of the pause before the next attack. */
	float PauseLeft = 0.f;
	bool bWasActing = false;
	bool bTargetWasBroken = false;
	/** The boss deflected by rule and owes an answer. */
	bool bCounterPending = false;
	int32 AttackSerial = 0;
	int32 LastAttackIndex = INDEX_NONE;

	/** The blows of the attack in progress, in montage seconds: when each lands and when its damage window closes. */
	TArray<float, TInlineAllocator<4>> StrikeTimes;
	TArray<float, TInlineAllocator<4>> StrikeEnds;
};
