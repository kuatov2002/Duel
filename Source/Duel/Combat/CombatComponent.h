#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Combat/CombatTypes.h"
#include "CombatComponent.generated.h"

class UCombatantData;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnHitResolved, const FHitResolution&);
DECLARE_MULTICAST_DELEGATE(FOnCombatEvent);

/**
 * Combat state shared by the player and the boss: health, posture, state tags and the
 * single place where an incoming hit is turned into an outcome (ResolveIncomingHit).
 *
 * Time sources (see Docs/DECISIONS.md, D2):
 *  - deflect windows use world game time, so they stretch with debug slow motion;
 *  - hitstop uses world real time and only touches the owner's CustomTimeDilation.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API UCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatComponent();

	/** Null = class defaults of UCombatantData (the document's player values). */
	UPROPERTY(EditAnywhere, Category = "Combat")
	TObjectPtr<UCombatantData> Data;

	const UCombatantData& GetData() const;

	// --- Input. Called from the input path only; a press is a deflect attempt, a hold is a guard. ---

	void PressGuard();
	void ReleaseGuard();

	// --- Hit resolution ---

	/** Order from section 4: i-frames, deflect, guard, hit. Applies damage, posture and feedback. */
	FHitResolution ResolveIncomingHit(const FAttackData& Attack);

	/** Adds posture damage. bCanBreak = false clamps just below the break (perfect deflect rule). */
	void AddPosture(float Amount, bool bCanBreak);

	/** Freezes the owner for a real-time duration without touching global time dilation. */
	void ApplyHitstop(float Seconds);

	/** Full reset used by the restart loop instead of reloading the level. */
	void ResetCombatState();

	// --- Queries ---

	float GetHealth() const { return Health; }
	float GetPosture() const { return Posture; }
	bool IsDead() const { return Health <= 0.f; }
	bool IsGuardHeld() const { return bGuardHeld; }
	bool IsPostureBroken() const;
	bool IsInHitstop() const { return HitstopEndRealTime > 0.0; }

	/** Perfect window the next press would get, after the spam penalty. */
	float GetNextPerfectWindow() const;
	int32 GetSpamCount() const { return SpamCount; }

	/** Newest last. Kept for the debug timeline and telemetry. */
	const TArray<FHitResolution>& GetRecentExchanges() const { return RecentExchanges; }

	UPROPERTY(VisibleInstanceOnly, Category = "Combat")
	FGameplayTagContainer StateTags;

	FOnHitResolved OnHitResolved;
	FOnCombatEvent OnPostureBroken;
	FOnCombatEvent OnDied;
	FOnCombatEvent OnReset;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool IsAttackInGuardArc(const AActor* Attacker) const;
	void BreakPosture();
	/** Hitstop on this fighter (and Other, if any), plus sound and camera shake. */
	void PlayFeedback(const FOutcomeFeedback& Feedback, UCombatComponent* Other);
	double GameTime() const;
	double RealTime() const;

	float Health = 0.f;
	float Posture = 0.f;

	bool bGuardHeld = false;
	/** Game time of the newest guard press that has not been spent on a deflect. */
	double PressGameTime = -1.e9;
	/** Perfect window that press earned, frozen at press time so later spam cannot change it. */
	float PressPerfectWindow = 0.f;
	/** Game time of the last press of any kind; drives the spam penalty only. */
	double LastAnyPressGameTime = -1.e9;
	int32 SpamCount = 0;

	double LastPostureDamageGameTime = -1.e9;
	double PostureBrokenUntilGameTime = 0.0;
	double HitstopEndRealTime = 0.0;

	TArray<FHitResolution> RecentExchanges;
};
