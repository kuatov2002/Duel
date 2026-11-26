#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Combat/CombatTypes.h"
#include "CombatComponent.generated.h"

class UActionData;
class UAnimMontage;
class UCombatantData;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnHitResolved, const FHitResolution&);
DECLARE_MULTICAST_DELEGATE(FOnCombatEvent);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnActionStarted, const UActionData*);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnContact, const FDeflectEvent&);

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

	/**
	 * Raises or lowers a plain guard with no deflect window. For AI: a boss that guards while it
	 * waits turns the player's free hits into posture damage on its block (section 3).
	 */
	void HoldGuard(bool bHold);

	// --- Actions (section 6). Every player request enters through TryActivateOrBuffer. ---

	/**
	 * Starts what the input asks for if the cancel rules allow it right now. Otherwise queues
	 * the press while the buffer window is open. Returns true if something started.
	 * Direction is the stick at the time of the press, used by dodges.
	 */
	bool TryActivateOrBuffer(EActionInput Input, const FVector2D& Direction = FVector2D::ZeroVector);

	/** Only guard cares about the button coming up. */
	void ReleaseInput(EActionInput Input);

	/** Starts an action unconditionally. Reactions and AI use this; players go through TryActivateOrBuffer. */
	void StartAction(const UActionData* Action, const FVector2D& Direction = FVector2D::ZeroVector);

	/** Ends the current action as if its montage had finished. */
	void EndAction();

	const UActionData* GetCurrentAction() const { return CurrentAction; }
	bool IsActionActive() const { return CurrentAction != nullptr; }
	/** Direction chosen for the current action by the dodge rule. */
	FVector2D GetActionDirection() const { return ActionDirection; }
	int32 GetNumBufferedInputs() const { return InputBuffer.Num(); }

	/** The stick right now, in the fighter's own frame: x to its right, y ahead of it. Fed every frame by the pawn. */
	void SetMoveIntent(const FVector2D& Intent) { MoveIntent = Intent; }
	FVector2D GetMoveIntent() const { return MoveIntent; }

	/**
	 * Opens or closes a window by hand. The windows of the current montage are opened by
	 * RefreshWindows; this is for tests and for code-driven actions. Windows are counted, so
	 * overlapping ones behave.
	 */
	void OpenWindow(FGameplayTag WindowTag);
	void CloseWindow(FGameplayTag WindowTag);

	/**
	 * Brings the open windows in line with the current montage position. Runs every tick after
	 * animation, and again before any input is judged, so a press never sees stale windows.
	 */
	void RefreshWindows();

	/** Degrees per second the fighter may turn towards its target, from the ANS_Tracking window it is in. */
	float GetTrackingRate() const { return TrackingRate; }

	FOnActionStarted OnActionStarted;

	// --- Hit resolution ---

	/** Order from section 4: i-frames, deflect, guard, hit. Applies damage, posture and feedback. */
	FHitResolution ResolveIncomingHit(const FAttackData& Attack);

	/** Adds posture damage. bCanBreak = false clamps just below the break (perfect deflect rule). */
	void AddPosture(float Amount, bool bCanBreak);

	/** Freezes the owner for a real-time duration without touching global time dilation. */
	void ApplyHitstop(float Seconds);

	/** An open enemy this fighter is close enough to and facing: the target of a deathblow, or null. */
	UCombatComponent* FindDeathblowTarget() const;

	/** Takes one life. Called on the victim by the fighter delivering the deathblow. */
	void ReceiveDeathblow(UCombatComponent* By);

	int32 GetLivesLeft() const { return LivesLeft; }

	/**
	 * How many hits in a row this fighter takes before it turns the next one away, in place of the
	 * data's AutoDeflectAfterHits. For an AI that chooses the number by its own state; negative = the data's.
	 */
	void SetAutoDeflectAfterHits(int32 Hits) { AutoDeflectOverride = Hits; }

	/**
	 * Set by an AI whose current blow is not its last: deflecting that blow does not throw the
	 * fighter back (REFERENCE_SPEC, C: blows in the middle of a series go on).
	 */
	bool bSeriesGoesOn = false;
	int32 GetHealChargesLeft() const { return HealChargesLeft; }

	/** Plays a pose or reaction that is not an action: it locks nothing and is skipped while an action runs. */
	void PlayReaction(UAnimMontage* Montage);

	/** Full reset used by the restart loop instead of reloading the level. */
	void ResetCombatState();

	// --- Queries ---

	float GetHealth() const { return Health; }
	float GetPosture() const { return Posture; }
	bool IsDead() const { return Health <= 0.f; }
	bool IsGuardHeld() const { return bGuardHeld; }
	bool IsPostureBroken() const;
	bool IsInHitstop() const { return HitstopEndRealTime > 0.0; }
	/** Game time at which the newest unspent guard press opened its deflect window. */
	double GetDeflectPressTime() const { return PressGameTime; }
	/** Jumping or falling. In the air nothing but landing is allowed: no attack, deflect, guard, step or heal. */
	bool IsAirborne() const;

	/** Perfect window the next press would get, after the spam penalty. */
	float GetNextPerfectWindow() const;
	int32 GetSpamCount() const { return SpamCount; }
	/** Spam count the next press would get. */
	int32 GetNextSpamCount() const;

	/** Newest last. Kept for the debug timeline and telemetry. */
	const TArray<FHitResolution>& GetRecentExchanges() const { return RecentExchanges; }

	UPROPERTY(VisibleInstanceOnly, Category = "Combat")
	FGameplayTagContainer StateTags;

	FOnHitResolved OnHitResolved;
	/** A contact this fighter took part in, on either side. All feedback hangs off this. */
	FOnContact OnContact;
	/** The guard button went down and the deflect window opened. */
	FOnCombatEvent OnGuardPressed;

	/** Takes its share of a contact: the hitstop, then the event for everything that shows it. */
	void ReceiveContact(const FDeflectEvent& Event);
	/** A press arrived just after an unanswered hit; the resolution now carries how late it was. */
	FOnHitResolved OnExchangeAmended;
	FOnCombatEvent OnPostureBroken;
	FOnCombatEvent OnDied;
	FOnCombatEvent OnReset;
	/** A deathblow took a life and another one is left: the next phase begins. */
	FOnCombatEvent OnLifeLost;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** One Anim Notify State of the current montage, copied out when the action starts. */
	struct FMontageWindow
	{
		FGameplayTag Tag;      // invalid for a tracking window
		float TrackingRate;    // used only by tracking windows
		float Start;           // montage time
		float End;
		bool bOpen;
	};

	struct FBufferedInput
	{
		EActionInput Input;
		FVector2D Direction;
		/** World real time: hitstop and slow motion must not age or preserve a press. */
		double RealTime;
	};

	bool CanStartNow(EActionInput Input) const;
	bool Execute(EActionInput Input, const FVector2D& Direction);
	/** Runs the oldest queued press that the rules allow now and drops the rest. */
	void DrainBuffer();
	void ClearActionState();
	/** Drops the current action so the guard can come up. */
	void CancelActionForGuard();
	void HandleMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	/** The directional variant of an action for a direction (x right, y forward), or the action itself. */
	const UActionData* PickVariant(const UActionData* Action, const FVector2D& Direction) const;
	/** Flinch or knockdown after a hit that landed, unless something protects the fighter from it. */
	void StartHitReaction(const FAttackData& Attack);
	class UAnimInstance* GetAnimInstance() const;

	UPROPERTY()
	TObjectPtr<const UActionData> CurrentAction;

	TArray<FMontageWindow> MontageWindows;

	TArray<FBufferedInput> InputBuffer;
	TMap<FGameplayTag, int32> WindowCounts;
	FVector2D MoveIntent = FVector2D::ZeroVector;
	FVector2D ActionDirection = FVector2D::ZeroVector;
	float TrackingRate = 0.f;

	bool IsAttackInGuardArc(const AActor* Attacker) const;
	void BreakPosture();
	void SetGuarding(bool bGuarding);
	/** Hitstop on this fighter (and Other, if any), plus sound and camera shake. */
	void SendContact(FDeflectEvent Event, UCombatComponent* Other);
	double GameTime() const;
	double RealTime() const;

	float Health = 0.f;
	float Posture = 0.f;
	int32 LivesLeft = 1;
	int32 HealChargesLeft = 0;

	int32 HitsTakenInARow = 0;
	int32 AutoDeflectOverride = -1;
	double LastHitTakenGameTime = -1.e9;
	/** Real time at which the deathblow slow motion this component started must end. 0 = none. */
	double SlowMotionEndRealTime = 0.0;

	/** The button itself. Survives stagger, death and reset: the player may hold it through them. */
	bool bGuardInputDown = false;
	/** Whether the character is actually guarding right now. */
	bool bGuardHeld = false;
	/** The button is up but the guard of a tap has not run out yet. */
	bool bGuardLingers = false;
	double LastGuardPressGameTime = -1.e9;
	/** Game time of the last deflect this fighter made, for the chain multiplier. */
	double LastDeflectGameTime = -1.e9;
	/** The guard button went down while the current action was running. */
	bool bGuardPressedThisAction = false;
	/** Inside StartAction: windows opening now are the action's first frame, not a point where it "became" cancellable. */
	bool bStartingAction = false;
	/** Game time of the newest guard press that has not been spent on a deflect. */
	double PressGameTime = -1.e9;
	/** Perfect window that press earned, frozen at press time so later spam cannot change it. */
	float PressPerfectWindow = 0.f;
	float PressLateWindowEnd = 0.f;
	/**
	 * The press before that one. A second press that lands just after contact must not erase
	 * a first press that was in time, so the resolver can fall back to this one.
	 */
	double PrevPressGameTime = -1.e9;
	float PrevPressPerfectWindow = 0.f;
	float PrevPressLateWindowEnd = 0.f;
	/** Game time of the last press of any kind; drives the spam penalty only. */
	double LastAnyPressGameTime = -1.e9;
	int32 SpamCount = 0;

	double LastPostureDamageGameTime = -1.e9;
	double PostureBrokenUntilGameTime = 0.0;
	double HitstopEndRealTime = 0.0;

	TArray<FHitResolution> RecentExchanges;
};
