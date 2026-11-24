#include "Combat/CombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Combat/ActionData.h"
#include "Combat/CombatNotifies.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/CombatantData.h"
#include "Combat/CombatDebug.h"
#include "Combat/DuelGameplayTags.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Not zero: a fully stopped actor divides by zero in a few animation and movement paths.
	constexpr float HitstopDilation = 0.02f;
	constexpr int32 MaxRecentExchanges = 8;
	// Blend between whatever the body was doing and the guard; the guard montage blends in as fast.
	constexpr float GuardBlendSeconds = 0.05f;
	// A press further than this from a hit is unrelated to it; only used for the debug readout.
	constexpr double PressRelevanceSeconds = 1.0;
}

UCombatComponent::UCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

const UCombatantData& UCombatComponent::GetData() const
{
	return Data ? *Data : *GetDefault<UCombatantData>();
}

double UCombatComponent::GameTime() const
{
	return GetWorld()->GetTimeSeconds();
}

double UCombatComponent::RealTime() const
{
	return GetWorld()->GetRealTimeSeconds();
}

void UCombatComponent::BeginPlay()
{
	Super::BeginPlay();
	ResetCombatState();
}

void UCombatComponent::ResetCombatState()
{
	if (CurrentAction)
	{
		const UActionData* Stopped = CurrentAction;
		ClearActionState();
		const ACharacter* Character = Cast<ACharacter>(GetOwner());
		if (UAnimInstance* Anim = (Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			Anim->Montage_Stop(0.f, Stopped->Montage);
		}
	}
	InputBuffer.Reset();
	WindowCounts.Reset();
	LivesLeft = GetData().Lives;
	HealChargesLeft = GetData().HealCharges;
	HitsTakenInARow = 0;
	LastHitTakenGameTime = -1.e9;
	if (SlowMotionEndRealTime > 0.0)
	{
		SlowMotionEndRealTime = 0.0;
		GetWorld()->GetWorldSettings()->SetTimeDilation(1.f);
	}

	Health = GetData().MaxHealth;
	Posture = 0.f;
	StateTags.Reset();
	PressGameTime = -1.e9;
	PrevPressGameTime = -1.e9;
	LastAnyPressGameTime = -1.e9;
	SpamCount = 0;
	LastPostureDamageGameTime = -1.e9;
	PostureBrokenUntilGameTime = 0.0;
	LastDeflectGameTime = -1.e9;
	LastGuardPressGameTime = -1.e9;
	bGuardLingers = false;
	HitstopEndRealTime = 0.0;
	GetOwner()->CustomTimeDilation = 1.f;
	RecentExchanges.Reset();
	// A button held through the restart keeps guarding, without a fresh deflect window.
	SetGuarding(bGuardInputDown);
	OnReset.Broadcast();
}

bool UCombatComponent::IsPostureBroken() const
{
	return StateTags.HasTagExact(DuelTags::State_PostureBroken);
}

int32 UCombatComponent::GetNextSpamCount() const
{
	return (GameTime() - LastAnyPressGameTime < GetData().SpamRepeatInterval) ? SpamCount + 1 : 0;
}

float UCombatComponent::GetNextPerfectWindow() const
{
	const UCombatantData& D = GetData();
	return FMath::Max(D.MinPerfectWindow, D.PerfectWindow - GetNextSpamCount() * D.SpamPenaltyPerPress);
}

bool UCombatComponent::IsAirborne() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return Character && Character->GetCharacterMovement()->IsFalling();
}

UAnimInstance* UCombatComponent::GetAnimInstance() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return (Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
}

void UCombatComponent::PlayReaction(UAnimMontage* Montage, bool bHoldFirstFrame)
{
	UAnimInstance* Anim = GetAnimInstance();
	if (!Montage || !Anim || CurrentAction)
	{
		return;
	}
	Anim->Montage_Play(Montage);
	if (bHoldFirstFrame)
	{
		Anim->Montage_Pause(Montage);
		// A held pose may be cut from a clip with root motion. While it is up it must not
		// count as root motion, or the movement component would pin the capsule in place.
		if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage))
		{
			Instance->PushDisableRootMotion();
		}
	}
}

void UCombatComponent::SetGuarding(bool bGuarding)
{
	if (bGuarding != bGuardHeld)
	{
		if (bGuarding)
		{
			PlayReaction(GetData().GuardMontage, true);
		}
		else if (UAnimInstance* Anim = GetAnimInstance())
		{
			Anim->Montage_Stop(0.15f, GetData().GuardMontage);
		}
	}
	bGuardHeld = bGuarding;
	bGuardLingers = bGuardLingers && bGuarding;
	if (bGuarding)
	{
		StateTags.AddTag(DuelTags::State_Guarding);
	}
	else
	{
		StateTags.RemoveTag(DuelTags::State_Guarding);
	}
}

void UCombatComponent::PressGuard()
{
	bGuardInputDown = true;
	if (IsDead() || IsPostureBroken() || IsAirborne())
	{
		return;
	}

	// The window is frozen here, at the press, so the answer to "was this perfect" is decided
	// by this press alone and not by whatever the player mashes afterwards.
	PrevPressGameTime = PressGameTime;
	PrevPressPerfectWindow = PressPerfectWindow;
	PrevPressLateWindowEnd = PressLateWindowEnd;

	const UCombatantData& D = GetData();
	PressPerfectWindow = GetNextPerfectWindow();
	SpamCount = GetNextSpamCount();
	PressLateWindowEnd = FMath::Max(PressPerfectWindow, D.LateWindowEnd - SpamCount * D.SpamLatePenaltyPerPress);

	const double Now = GameTime();
	LastAnyPressGameTime = Now;
	PressGameTime = Now;
	SetGuarding(true);

	// Debug readout: a press that arrives just after an unanswered hit is shown as "late by N ms".
	if (RecentExchanges.Num() > 0)
	{
		FHitResolution& Last = RecentExchanges.Last();
		if (Last.Outcome == EHitOutcome::Hit && !Last.bHadPress && Now - Last.HitTime < PressRelevanceSeconds)
		{
			Last.bHadPress = true;
			Last.PressOffsetMs = static_cast<float>((Now - Last.HitTime) * 1000.0);
			Last.PerfectWindowMs = PressPerfectWindow * 1000.f;
			OnExchangeAmended.Broadcast(Last);
		}
	}
	LastGuardPressGameTime = Now;
	OnGuardPressed.Broadcast();
}

void UCombatComponent::HoldGuard(bool bHold)
{
	bGuardInputDown = bHold;
	SetGuarding(bHold && !IsDead() && !IsPostureBroken());
}

void UCombatComponent::ReleaseGuard()
{
	bGuardInputDown = false;
	// A tap is a deflect window and then a short guard: the guard outlives the button until
	// TapGuardSeconds after the press (REFERENCE_SPEC, A). Tick drops it.
	if (bGuardHeld && GameTime() < LastGuardPressGameTime + GetData().TapGuardSeconds)
	{
		bGuardLingers = true;
		return;
	}
	SetGuarding(false);
}

bool UCombatComponent::IsAttackInGuardArc(const AActor* Attacker) const
{
	if (!Attacker)
	{
		return true;
	}
	const FVector ToAttacker = (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
	const float CosHalfArc = FMath::Cos(FMath::DegreesToRadians(GetData().GuardArcDegrees * 0.5f));
	return FVector::DotProduct(GetOwner()->GetActorForwardVector().GetSafeNormal2D(), ToAttacker) >= CosHalfArc;
}

FHitResolution UCombatComponent::ResolveIncomingHit(const FAttackData& Attack)
{
	FHitResolution Result;
	Result.AttackId = Attack.AttackId;
	Result.HitTime = Attack.HitTime >= 0.0 ? Attack.HitTime : GameTime();

	if (IsDead())
	{
		// Section 13.5: a hit that lands after death does nothing and is not reported.
		Result.Outcome = EHitOutcome::Avoided;
		return Result;
	}

	const UCombatantData& D = GetData();
	const bool bWasPostureBroken = IsPostureBroken();

	// Single source of truth for timing: contact time from the hit detector against the press
	// timestamp. Notify windows are never consulted here.
	double UsedPressTime = PressGameTime;
	float UsedPerfectWindow = PressPerfectWindow;
	float UsedLateWindowEnd = PressLateWindowEnd;
	// The newest press came after contact, but the one before it was in time: that one answers the hit.
	const bool bUsePreviousPress = Result.HitTime < PressGameTime
		&& PrevPressGameTime <= Result.HitTime
		&& Result.HitTime - PrevPressGameTime <= PrevPressLateWindowEnd;
	if (bUsePreviousPress)
	{
		UsedPressTime = PrevPressGameTime;
		UsedPerfectWindow = PrevPressPerfectWindow;
		UsedLateWindowEnd = PrevPressLateWindowEnd;
	}

	const double SincePress = Result.HitTime - UsedPressTime;
	Result.bHadPress = FMath::Abs(SincePress) < PressRelevanceSeconds;
	Result.PressOffsetMs = Result.bHadPress ? static_cast<float>(-SincePress * 1000.0) : 0.f;
	Result.PerfectWindowMs = Result.bHadPress ? UsedPerfectWindow * 1000.f : 0.f;

	// A press after contact (SincePress < 0) defends nothing, even if it was in the same frame.
	// Nothing defends in the air: a jump answers sweeps, not blades (DECISIONS, D16).
	const bool bCanDefend = !bWasPostureBroken && !IsAirborne() && SincePress >= 0.0 && IsAttackInGuardArc(Attack.Instigator.Get());

	if (StateTags.HasTagExact(DuelTags::State_Invulnerable))
	{
		Result.Outcome = EHitOutcome::Avoided;
	}
	else if (bCanDefend && Attack.bCanDeflect && Attack.PerilousType != EPerilousType::Sweep && SincePress <= UsedLateWindowEnd)
	{
		Result.Outcome = SincePress <= UsedPerfectWindow ? EHitOutcome::PerfectDeflect : EHitOutcome::LateDeflect;
	}
	else if (bCanDefend && bGuardHeld && Attack.bCanGuard && Attack.PerilousType == EPerilousType::None)
	{
		Result.Outcome = EHitOutcome::Guard;
	}
	else
	{
		Result.Outcome = EHitOutcome::Hit;
	}

	// Turn taking (section 4): a fighter that has been hit enough times in a row deflects the
	// next hit by rule. It stops the boss from being stun-locked and hands the turn back.
	if (Result.HitTime - LastHitTakenGameTime > D.HitStreakResetSeconds)
	{
		HitsTakenInARow = 0;
	}
	// For a fighter that blocks between its attacks, blows on the block are part of the streak
	// too (REFERENCE_SPEC, E: the third blow in a row is deflected, on the body or on the block),
	// and it does not deflect in the middle of its own swing.
	const bool bBlockedInStreak = D.bBlockedBlowsCountForAutoDeflect && Result.Outcome == EHitOutcome::Guard;
	const bool bMayAutoDeflect = !D.bBlockedBlowsCountForAutoDeflect || !StateTags.HasTagExact(DuelTags::State_SuperArmor);
	if ((Result.Outcome == EHitOutcome::Hit || bBlockedInStreak) && bMayAutoDeflect && !bWasPostureBroken && D.AutoDeflectAfterHits > 0 && HitsTakenInARow >= D.AutoDeflectAfterHits)
	{
		Result.Outcome = EHitOutcome::PerfectDeflect;
		Result.bAutoDeflected = true;
	}
	if (Result.Outcome == EHitOutcome::Hit || (bBlockedInStreak && !Result.bAutoDeflected))
	{
		++HitsTakenInARow;
		LastHitTakenGameTime = Result.HitTime;
	}
	else if (Result.Outcome != EHitOutcome::Avoided)
	{
		HitsTakenInARow = 0;
	}

	AActor* Attacker = Attack.Instigator.Get();
	UCombatComponent* AttackerCombat = Attacker ? Attacker->FindComponentByClass<UCombatComponent>() : nullptr;

	switch (Result.Outcome)
	{
	case EHitOutcome::PerfectDeflect:
	case EHitOutcome::LateDeflect:
	{
		const bool bPerfect = Result.Outcome == EHitOutcome::PerfectDeflect;
		// A perfect deflect never breaks the defender, even on a full bar.
		AddPosture(bPerfect ? D.PostureOnPerfectDeflect : D.PostureOnLateDeflect, !bPerfect);
		if (AttackerCombat)
		{
			// Deflects in quick succession press harder (REFERENCE_SPEC, D).
			const float Chain = Result.HitTime - LastDeflectGameTime <= D.DeflectChainSeconds ? D.DeflectChainMultiplier : 1.f;
			AttackerCombat->AddPosture((bPerfect ? D.AttackerPostureOnPerfectDeflect : D.AttackerPostureOnLateDeflect) * Chain, true);
		}
		LastDeflectGameTime = Result.HitTime;
		// Success clears the spam penalty and spends the press, so a fast series is deflected
		// by rhythmic presses while one press cannot answer two hits.
		SpamCount = 0;
		LastAnyPressGameTime = -1.e9;
		PrevPressGameTime = -1.e9;
		if (!bUsePreviousPress)
		{
			PressGameTime = -1.e9;
		}
		break;
	}
	case EHitOutcome::Guard:
		Result.DamageDealt = Attack.Damage * D.GuardChipFraction;
		AddPosture(Attack.bHeavy ? D.PostureOnGuardHeavy : D.PostureOnGuard, true);
		break;
	case EHitOutcome::Hit:
		Result.DamageDealt = Attack.Damage;
		AddPosture(D.PostureOnHit, true);
		break;
	default:
		break;
	}

	if (Result.Outcome == EHitOutcome::PerfectDeflect || Result.Outcome == EHitOutcome::LateDeflect)
	{
		PlayReaction(D.DeflectMontage);
	}

	if (DuelDebug::GodMode())
	{
		const APawn* OwnerPawn = Cast<APawn>(GetOwner());
		if (OwnerPawn && Cast<APlayerController>(OwnerPawn->GetController()))
		{
			Result.DamageDealt = 0.f;
		}
	}

	if (Result.DamageDealt > 0.f)
	{
		Health = FMath::Max(0.f, Health - Result.DamageDealt);
		if (IsDead() && D.bDiesOnlyByDeathblow)
		{
			// An empty health bar opens this fighter for a deathblow instead of killing it (section 2.8).
			Health = 1.f;
			if (!IsPostureBroken())
			{
				BreakPosture();
			}
		}
		else if (IsDead())
		{
			Result.bKilled = true;
			SetGuarding(false);
			StateTags.AddTag(DuelTags::State_Dead);
		}
	}
	Result.bPostureBroken = !bWasPostureBroken && IsPostureBroken();

	if (Result.Outcome == EHitOutcome::Hit && !Result.bKilled && !IsPostureBroken())
	{
		StartHitReaction(Attack);
	}

	if (const FOutcomeFeedback* OutcomeFeedback = D.Feedback.Find(Result.Outcome))
	{
		// Where the weapons meet: a little in front of the defender, at chest height.
		FVector Contact = Attack.ContactPoint;
		if (Contact.IsZero())
		{
			Contact = GetOwner()->GetActorLocation();
			if (Attacker)
			{
				Contact += (Attacker->GetActorLocation() - Contact).GetSafeNormal2D() * 70.f;
			}
		}
		FDeflectEvent Event;
		Event.Attacker = Attacker;
		Event.Grade = Result.Outcome;
		Event.ContactPoint = Contact;
		Event.Normal = Attacker ? (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
		Event.AttackerBladeBase = Attack.BladeBase;
		Event.AttackerBladeTip = Attack.BladeTip;
		Event.AttackerTipVelocity = Attack.TipVelocity;
		Event.AttackerMontageTime = Attack.MontageTime;
		Event.bLastOfSeries = Attack.bLastOfSeries;
		Event.bAutoDeflected = Result.bAutoDeflected;
		Event.bGuardBouncesBlade = D.bGuardBouncesBlades;
		Event.Feedback = *OutcomeFeedback;
		SendContact(Event, AttackerCombat);
	}

	RecentExchanges.Add(Result);
	if (RecentExchanges.Num() > MaxRecentExchanges)
	{
		RecentExchanges.RemoveAt(0);
	}

	OnHitResolved.Broadcast(Result);
	if (Result.bKilled)
	{
		OnDied.Broadcast();
	}
	return Result;
}

void UCombatComponent::AddPosture(float Amount, bool bCanBreak)
{
	if (Amount <= 0.f || IsDead() || IsPostureBroken())
	{
		return;
	}
	LastPostureDamageGameTime = GameTime();
	const float MaxPosture = GetData().MaxPosture;
	Posture = FMath::Min(MaxPosture, Posture + Amount);
	if (Posture >= MaxPosture && bCanBreak)
	{
		BreakPosture();
	}
}

void UCombatComponent::BreakPosture()
{
	if (CurrentAction)
	{
		// Whatever the fighter was doing ends here.
		const UActionData* Interrupted = CurrentAction;
		ClearActionState();
		if (UAnimInstance* Anim = GetAnimInstance())
		{
			Anim->Montage_Stop(0.1f, Interrupted->Montage);
		}
	}
	InputBuffer.Reset();
	SetGuarding(false);
	PlayReaction(GetData().PostureBreakMontage);
	StateTags.AddTag(DuelTags::State_PostureBroken);
	PostureBrokenUntilGameTime = GameTime() + GetData().PostureBreakDuration;
	FDeflectEvent Event;
	Event.Moment = TEXT("PostureBreak");
	Event.ContactPoint = GetOwner()->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	Event.Feedback = GetData().PostureBreakFeedback;
	SendContact(Event, nullptr);
	OnPostureBroken.Broadcast();
}

void UCombatComponent::ApplyHitstop(float Seconds)
{
	Seconds *= DuelDebug::HitstopScale();
	if (Seconds <= 0.f)
	{
		return;
	}
	// Per-actor dilation only: global dilation would also slow UI, audio and timers.
	GetOwner()->CustomTimeDilation = HitstopDilation;
	HitstopEndRealTime = FMath::Max(HitstopEndRealTime, RealTime() + Seconds);
}

void UCombatComponent::SendContact(FDeflectEvent Event, UCombatComponent* Other)
{
	// One event, both fighters, the same frame: the two sides of a contact cannot drift apart.
	Event.Defender = GetOwner();
	Event.Time = GameTime();
	ReceiveContact(Event);
	if (Other && Other != this)
	{
		Other->ReceiveContact(Event);
	}
}

void UCombatComponent::ReceiveContact(const FDeflectEvent& Event)
{
	// The same hitstop for both (REFERENCE_SPEC, B). What the contact looks and sounds like
	// is up to whoever listens: UContactFeedbackComponent, the HUD.
	ApplyHitstop(Event.Feedback.Hitstop);
	OnContact.Broadcast(Event);
}

void UCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (SlowMotionEndRealTime > 0.0 && RealTime() >= SlowMotionEndRealTime)
	{
		SlowMotionEndRealTime = 0.0;
		GetWorld()->GetWorldSettings()->SetTimeDilation(1.f);
	}

	RefreshWindows();

	// Checked against real time because DeltaTime here is already scaled by the hitstop itself.
	if (HitstopEndRealTime > 0.0 && RealTime() >= HitstopEndRealTime)
	{
		HitstopEndRealTime = 0.0;
		GetOwner()->CustomTimeDilation = 1.f;
	}

	if (IsDead())
	{
		return;
	}

	const UCombatantData& D = GetData();
	const double Now = GameTime();

	if (IsPostureBroken())
	{
		if (Now >= PostureBrokenUntilGameTime)
		{
			StateTags.RemoveTag(DuelTags::State_PostureBroken);
			Posture = D.MaxPosture * D.PostureAfterBreakFraction;
			LastPostureDamageGameTime = Now;
			// Still holding the button after the stagger: the guard comes back up by itself.
			SetGuarding(bGuardInputDown);
		}
		return;
	}

	if (bGuardLingers && (bGuardInputDown || Now >= LastGuardPressGameTime + D.TapGuardSeconds))
	{
		// The tap's guard has run out, or the button is held again and the guard is simply held.
		bGuardLingers = false;
		SetGuarding(bGuardInputDown);
	}

	if (bGuardInputDown && !bGuardHeld && !CurrentAction && !IsAirborne())
	{
		// The button was held through a jump (or pressed in the air): the guard comes up on the
		// ground, with no deflect window.
		SetGuarding(true);
	}

	const bool bAttackBlocksRegen =!D.bRegenWhileAttacking && StateTags.HasTagExact(DuelTags::State_Attacking);
	if (Posture > 0.f && !bAttackBlocksRegen && Now - LastPostureDamageGameTime >= D.PostureRegenDelay)
	{
		float Rate = D.PostureRegenPerSecond;
		if (bGuardHeld)
		{
			Rate *= D.GuardRegenMultiplier;
		}
		if (D.RegenByHealthFraction)
		{
			Rate *= D.RegenByHealthFraction->GetFloatValue(Health / D.MaxHealth);
		}
		Posture = FMath::Max(0.f, Posture - Rate * DeltaTime);
	}
}

// ---------------------------------------------------------------------------------------------
// Actions, input buffer and cancel rules (section 6)
// ---------------------------------------------------------------------------------------------

namespace
{
	FGameplayTag CancelWindowFor(EActionInput Input)
	{
		switch (Input)
		{
		case EActionInput::Attack: return DuelTags::Window_Cancel_Attack;
		case EActionInput::Guard: return DuelTags::Window_Cancel_Guard;
		case EActionInput::Dodge: return DuelTags::Window_Cancel_Dodge;
		case EActionInput::Jump: return DuelTags::Window_Cancel_Jump;
		default: return DuelTags::Window_Cancel_Heal;
		}
	}
}

bool UCombatComponent::CanStartNow(EActionInput Input) const
{
	if (IsDead() || IsPostureBroken())
	{
		return false;
	}
	// The air row of the cancel table: every "no". A jump cannot start in the air either, but
	// that is the movement component's call (CanJump).
	if (Input != EActionInput::Jump && IsAirborne())
	{
		return false;
	}
	if (Input == EActionInput::Heal && HealChargesLeft <= 0)
	{
		return false;
	}
	if (!CurrentAction)
	{
		return true;
	}
	// The whole cancel table is data: the current montage opens Window.Cancel.<X> where the
	// table says X may interrupt it. An attack additionally chains through the combo window.
	return StateTags.HasTagExact(CancelWindowFor(Input))
		|| (Input == EActionInput::Attack && StateTags.HasTagExact(DuelTags::Window_Combo));
}

bool UCombatComponent::TryActivateOrBuffer(EActionInput Input, const FVector2D& Direction)
{
	if (Input == EActionInput::Guard)
	{
		// The button state is tracked even when the guard cannot come up yet.
		bGuardInputDown = true;
	}
	RefreshWindows();

	if (CanStartNow(Input))
	{
		if (Input == EActionInput::Guard || Input == EActionInput::Dodge)
		{
			InputBuffer.Reset();
		}
		return Execute(Input, Direction);
	}
	// A defensive press is never dropped while an action is in the way: it waits for the first
	// frame that may be cancelled (DECISIONS, D21). The buffer gate on the montage is for
	// everything else, so that an attack mashed early does not come out later.
	const bool bDefensive = Input == EActionInput::Guard || Input == EActionInput::Dodge;
	if (bDefensive ? CurrentAction != nullptr : StateTags.HasTagExact(DuelTags::Window_BufferOpen))
	{
		InputBuffer.Add({ Input, Direction, RealTime() });
	}
	bGuardPressedThisAction |= Input == EActionInput::Guard && CurrentAction != nullptr;
	return false;
}

void UCombatComponent::ReleaseInput(EActionInput Input)
{
	if (Input == EActionInput::Guard)
	{
		ReleaseGuard();
	}
}

void UCombatComponent::CancelActionForGuard()
{
	if (!CurrentAction)
	{
		return;
	}
	const UActionData* Cancelled = CurrentAction;
	ClearActionState();
	if (UAnimInstance* Anim = GetAnimInstance())
	{
		// As short as the guard pose's own blend-in: the body must not linger in the swing.
		Anim->Montage_Stop(GuardBlendSeconds, Cancelled->Montage);
	}
}

bool UCombatComponent::Execute(EActionInput Input, const FVector2D& Direction)
{
	if (Input == EActionInput::Guard)
	{
		// Guard is an Instant cancel: the attack is dropped, not finished.
		CancelActionForGuard();
		// A queued tap still deflects when it finally runs, even though the button is already up.
		const bool bStillDown = bGuardInputDown;
		PressGuard();
		if (!bStillDown)
		{
			ReleaseGuard();
		}
		return true;
	}

	if (Input == EActionInput::Jump)
	{
		ACharacter* Character = Cast<ACharacter>(GetOwner());
		if (!Character || !Character->CanJump())
		{
			return false;
		}
		if (CurrentAction)
		{
			const UActionData* Cancelled = CurrentAction;
			ClearActionState();
			if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
			{
				Anim->Montage_Stop(0.1f, Cancelled->Montage);
			}
		}
		// The guard comes down for the jump and returns on landing if the button is still held.
		SetGuarding(false);
		Character->Jump();
		return true;
	}

	if (Input == EActionInput::Attack)
	{
		if (UCombatComponent* Victim = FindDeathblowTarget())
		{
			// No prompt on screen: the same attack button, pressed next to an open enemy.
			if (const UActionData* Deathblow = GetData().DeathblowAction)
			{
				StartAction(Deathblow, Direction);
			}
			Victim->ReceiveDeathblow(this);
			return true;
		}
	}

	const UActionData* Next = nullptr;
	if (Input == EActionInput::Attack && CurrentAction && StateTags.HasTagExact(DuelTags::Window_Combo))
	{
		Next = CurrentAction->ComboNext;
	}
	if (!Next)
	{
		const TObjectPtr<UActionData>* Found = GetData().Actions.Find(Input);
		Next = Found ? Found->Get() : nullptr;
	}
	if (!Next)
	{
		return false;
	}
	// Same rule StartAction uses for the direction itself: the stick now, if it is tilted.
	Next = PickVariant(Next, MoveIntent.Size() > GetData().DodgeRedirectThreshold ? MoveIntent : Direction);
	StartAction(Next, Direction);
	return true;
}

void UCombatComponent::StartAction(const UActionData* Action, const FVector2D& Direction)
{
	if (!Action)
	{
		return;
	}
	ClearActionState();
	SetGuarding(false);

	CurrentAction = Action;
	// A dodge that waited in the buffer goes where the stick points now, if it points anywhere.
	ActionDirection = MoveIntent.Size() > GetData().DodgeRedirectThreshold ? MoveIntent : Direction;
	if (Action->StateTag.IsValid())
	{
		StateTags.AddTag(Action->StateTag);
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = (Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && Action->Montage)
	{
		Character->SetAnimRootMotionTranslationScale(Action->RootMotionScale);
		Anim->Montage_Play(Action->Montage, Action->PlayRate, EMontagePlayReturnType::MontageLength, Action->MontageStartTime);

		// Copy the montage's window markup. From here on windows follow the montage position
		// and never wait for a notify callback (see RefreshWindows).
		for (const FAnimNotifyEvent& Event : Action->Montage->Notifies)
		{
			if (const UANS_CombatWindow* Window = Cast<UANS_CombatWindow>(Event.NotifyStateClass))
			{
				MontageWindows.Add({ Window->GetWindowTag(), 0.f, Event.GetTriggerTime(), Event.GetEndTriggerTime(), false });
			}
			else if (Cast<UANS_HitWindow>(Event.NotifyStateClass))
			{
				MontageWindows.Add({ DuelTags::Window_HitActive, 0.f, Event.GetTriggerTime(), Event.GetEndTriggerTime(), false });
			}
			else if (const UANS_Tracking* Tracking = Cast<UANS_Tracking>(Event.NotifyStateClass))
			{
				MontageWindows.Add({ FGameplayTag(), Tracking->Rate, Event.GetTriggerTime(), Event.GetEndTriggerTime(), false });
			}
		}
		// Blending out, not fully ended: the action is over when its last frame is reached, not a blend later.
		FOnMontageBlendingOutStarted EndDelegate;
		EndDelegate.BindUObject(this, &UCombatComponent::HandleMontageEnded);
		Anim->Montage_SetBlendingOutDelegate(EndDelegate, Action->Montage);
	}
	OnActionStarted.Broadcast(Action);
	// Windows that start at the first frame (cancel into guard, for one) are open at once.
	bStartingAction = true;
	RefreshWindows();
	bStartingAction = false;
}

void UCombatComponent::RefreshWindows()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = (Character && Character->GetMesh()) ? Character->GetMesh()->GetAnimInstance() : nullptr;
	if (!CurrentAction || !CurrentAction->Montage || !Anim || !Anim->Montage_IsPlaying(CurrentAction->Montage))
	{
		return;
	}
	// Opening a window can start the next action, which replaces everything read below.
	const UActionData* Action = CurrentAction;
	const float Position = Anim->Montage_GetPosition(Action->Montage);

	if (Action->MontageEndTime > 0.f && Position >= Action->MontageEndTime)
	{
		// The rest of the clip is a slow return to idle that the design does not wait for.
		Anim->Montage_Stop(Action->Montage->BlendOut.GetBlendTime(), Action->Montage);
		EndAction();
		return;
	}

	TrackingRate = 0.f;
	for (int32 Index = 0; Index < MontageWindows.Num() && CurrentAction == Action; ++Index)
	{
		FMontageWindow& Window = MontageWindows[Index];
		const bool bInside = Position >= Window.Start && Position < Window.End;
		if (!Window.Tag.IsValid())
		{
			TrackingRate = bInside ? Window.TrackingRate : TrackingRate;
		}
		else if (bInside != Window.bOpen)
		{
			Window.bOpen = bInside;
			const FGameplayTag Tag = Window.Tag;
			if (bInside)
			{
				OpenWindow(Tag);
			}
			else
			{
				CloseWindow(Tag);
			}
		}
	}
}

void UCombatComponent::HandleMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// An interrupted montage was replaced by the next action, which is already current.
	if (!bInterrupted && CurrentAction && CurrentAction->Montage == Montage)
	{
		EndAction();
	}
}

void UCombatComponent::ClearActionState()
{
	if (CurrentAction && CurrentAction->StateTag.IsValid())
	{
		StateTags.RemoveTag(CurrentAction->StateTag);
	}
	for (const TPair<FGameplayTag, int32>& Window : WindowCounts)
	{
		StateTags.RemoveTag(Window.Key);
	}
	WindowCounts.Reset();
	MontageWindows.Reset();
	CurrentAction = nullptr;
	bGuardPressedThisAction = false;
	TrackingRate = 0.f;
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->SetAnimRootMotionTranslationScale(1.f);
	}
}

void UCombatComponent::EndAction()
{
	if (!CurrentAction)
	{
		return;
	}
	if (CurrentAction->HealFraction > 0.f && HealChargesLeft > 0 && !IsDead())
	{
		// Only here, at the natural end: every interruption goes through ClearActionState instead,
		// so a heal that was knocked out of restores nothing and keeps its charge (DECISIONS, D19).
		--HealChargesLeft;
		Health = FMath::Min(GetData().MaxHealth, Health + GetData().MaxHealth * CurrentAction->HealFraction);
	}
	ClearActionState();
	// Back to neutral: anything still waiting in the buffer may run now.
	DrainBuffer();
	if (!CurrentAction && bGuardInputDown && !bGuardHeld && !IsDead() && !IsPostureBroken())
	{
		// The button was held through the action: the guard comes up, with no deflect window.
		SetGuarding(true);
	}
}

void UCombatComponent::OpenWindow(FGameplayTag WindowTag)
{
	if (!WindowTag.IsValid())
	{
		return;
	}
	if (++WindowCounts.FindOrAdd(WindowTag) == 1)
	{
		StateTags.AddTag(WindowTag);
		DrainBuffer();
		// Holding is a state, not an event: a button pressed during this action and still down
		// when the action can first be left raises the guard, even if the press itself has aged
		// out of the buffer. No deflect window: that belongs to a press, and this one is old.
		// A button that was already down when the action began waits for its end instead,
		// or holding guard would cut every attack and step short.
		if (WindowTag == DuelTags::Window_Cancel_Guard && !bStartingAction && CurrentAction && bGuardPressedThisAction
			&& bGuardInputDown && !bGuardHeld && !IsDead() && !IsPostureBroken() && !IsAirborne())
		{
			CancelActionForGuard();
			InputBuffer.Reset();
			SetGuarding(true);
		}
	}
}

void UCombatComponent::CloseWindow(FGameplayTag WindowTag)
{
	int32* Count = WindowCounts.Find(WindowTag);
	if (Count && --(*Count) <= 0)
	{
		WindowCounts.Remove(WindowTag);
		StateTags.RemoveTag(WindowTag);
	}
}

void UCombatComponent::DrainBuffer()
{
	const double Now = RealTime();
	const double MaxAge = GetData().InputBufferSeconds;
	InputBuffer.RemoveAll([Now, MaxAge](const FBufferedInput& Entry) { return Now - Entry.RealTime > MaxAge; });

	// Defence first, the newest press of it: it outranks any attack queued with it and wipes
	// the queue, so nothing swings after the player asked to defend.
	for (int32 Index = InputBuffer.Num() - 1; Index >= 0; --Index)
	{
		const FBufferedInput Entry = InputBuffer[Index];
		if ((Entry.Input == EActionInput::Guard || Entry.Input == EActionInput::Dodge) && CanStartNow(Entry.Input))
		{
			InputBuffer.Reset();
			Execute(Entry.Input, Entry.Direction);
			return;
		}
	}

	// Then oldest first, one action per window; whatever is left is discarded so a mash does not
	// play out as a string of unwanted actions.
	for (int32 Index = 0; Index < InputBuffer.Num(); ++Index)
	{
		const FBufferedInput Entry = InputBuffer[Index];
		if (CanStartNow(Entry.Input))
		{
			InputBuffer.Reset();
			Execute(Entry.Input, Entry.Direction);
			return;
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Reactions, lives and the deathblow (sections 2.8 and 4)
// ---------------------------------------------------------------------------------------------

const UActionData* UCombatComponent::PickVariant(const UActionData* Action, const FVector2D& Direction) const
{
	if (!Action || Action->DirectionalVariants.Num() != 4)
	{
		return Action;
	}
	int32 Variant = 0; // forward, also for no direction at all
	if (FMath::Abs(Direction.X) > FMath::Abs(Direction.Y))
	{
		Variant = Direction.X < 0.f ? 2 : 3;
	}
	else if (Direction.Y < 0.f)
	{
		Variant = 1;
	}
	return Action->DirectionalVariants[Variant] ? Action->DirectionalVariants[Variant].Get() : Action;
}

void UCombatComponent::StartHitReaction(const FAttackData& Attack)
{
	if (StateTags.HasTagExact(DuelTags::State_SuperArmor))
	{
		return;
	}
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const bool bIsPlayer = OwnerPawn && Cast<APlayerController>(OwnerPawn->GetController());
	if (bIsPlayer && StateTags.HasTagExact(DuelTags::Window_HitActive))
	{
		// Both struck on the same frames: both take the damage, but the player is not staggered.
		// Fairness over symmetry (section 4).
		return;
	}

	const UCombatantData& D = GetData();
	const UActionData* Reaction = (Attack.Damage >= D.KnockdownDamage && D.KnockdownAction) ? D.KnockdownAction.Get() : D.FlinchAction.Get();
	if (!Reaction)
	{
		PlayReaction(D.HitReactMontage);
		return;
	}

	// Which way the hit came from, in the fighter's own frame: x right, y forward.
	FVector2D From(0.f, 1.f);
	if (const AActor* Attacker = Attack.Instigator.Get())
	{
		const FVector Local = GetOwner()->GetActorTransform().InverseTransformVectorNoScale(Attacker->GetActorLocation() - GetOwner()->GetActorLocation());
		From = FVector2D(Local.Y, Local.X);
	}
	InputBuffer.Reset();
	StartAction(PickVariant(Reaction, From), From);
}

UCombatComponent* UCombatComponent::FindDeathblowTarget() const
{
	if (IsDead() || IsPostureBroken())
	{
		return nullptr;
	}
	const UCombatantData& D = GetData();
	const FVector Origin = GetOwner()->GetActorLocation();
	const FVector Forward = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
	const float CosHalfArc = FMath::Cos(FMath::DegreesToRadians(D.DeathblowArcDegrees * 0.5f));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UCombatComponent* Other = *It != GetOwner() ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (!Other || !Other->IsPostureBroken() || Other->IsDead() || !Other->GetData().bDiesOnlyByDeathblow)
		{
			continue;
		}
		const FVector ToOther = It->GetActorLocation() - Origin;
		if (ToOther.SizeSquared2D() <= FMath::Square(D.DeathblowRange) && FVector::DotProduct(Forward, ToOther.GetSafeNormal2D()) >= CosHalfArc)
		{
			return Other;
		}
	}
	return nullptr;
}

void UCombatComponent::ReceiveDeathblow(UCombatComponent* By)
{
	const UCombatantData& D = GetData();
	--LivesLeft;
	StateTags.RemoveTag(DuelTags::State_PostureBroken);
	Posture = 0.f;
	HitsTakenInARow = 0;

	FDeflectEvent Event;
	Event.Moment = TEXT("Deathblow");
	Event.Attacker = By ? By->GetOwner() : nullptr;
	Event.ContactPoint = GetOwner()->GetActorLocation() + FVector(0.f, 0.f, 80.f);
	Event.Feedback = D.DeathblowFeedback;
	SendContact(Event, By);
	if (D.DeathblowSlowMotionSeconds > 0.f)
	{
		GetWorld()->GetWorldSettings()->SetTimeDilation(D.DeathblowSlowMotion);
		SlowMotionEndRealTime = RealTime() + D.DeathblowSlowMotionSeconds;
	}

	if (LivesLeft > 0)
	{
		Health = D.MaxHealth;
		LastPostureDamageGameTime = GameTime();
		OnLifeLost.Broadcast();
	}
	else
	{
		Health = 0.f;
		StateTags.AddTag(DuelTags::State_Dead);
		OnDied.Broadcast();
	}
}
