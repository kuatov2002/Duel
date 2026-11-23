#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Combat/CombatDebug.h"
#include "Combat/DuelGameplayTags.h"
#include "Combat/DuelHitCameraShake.h"
#include "Combat/OutcomeFlash.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Not zero: a fully stopped actor divides by zero in a few animation and movement paths.
	constexpr float HitstopDilation = 0.02f;
	constexpr int32 MaxRecentExchanges = 8;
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
	Health = GetData().MaxHealth;
	Posture = 0.f;
	StateTags.Reset();
	PressGameTime = -1.e9;
	PrevPressGameTime = -1.e9;
	LastAnyPressGameTime = -1.e9;
	SpamCount = 0;
	LastPostureDamageGameTime = -1.e9;
	PostureBrokenUntilGameTime = 0.0;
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

void UCombatComponent::SetGuarding(bool bGuarding)
{
	bGuardHeld = bGuarding;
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
	if (IsDead() || IsPostureBroken())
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
}

void UCombatComponent::ReleaseGuard()
{
	bGuardInputDown = false;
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
	const bool bCanDefend = !bWasPostureBroken && SincePress >= 0.0 && IsAttackInGuardArc(Attack.Instigator.Get());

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
			AttackerCombat->AddPosture(bPerfect ? D.AttackerPostureOnPerfectDeflect : D.AttackerPostureOnLateDeflect, true);
		}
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
		if (IsDead())
		{
			Result.bKilled = true;
			SetGuarding(false);
			StateTags.AddTag(DuelTags::State_Dead);
		}
	}
	Result.bPostureBroken = !bWasPostureBroken && IsPostureBroken();

	if (const FOutcomeFeedback* OutcomeFeedback = D.Feedback.Find(Result.Outcome))
	{
		// Where the weapons meet: a little in front of the defender, at chest height.
		FVector Contact = GetOwner()->GetActorLocation();
		if (Attacker)
		{
			Contact += (Attacker->GetActorLocation() - Contact).GetSafeNormal2D() * 70.f;
		}
		PlayFeedback(*OutcomeFeedback, AttackerCombat, Contact);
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
	SetGuarding(false);
	StateTags.AddTag(DuelTags::State_PostureBroken);
	PostureBrokenUntilGameTime = GameTime() + GetData().PostureBreakDuration;
	PlayFeedback(GetData().PostureBreakFeedback, nullptr, GetOwner()->GetActorLocation() + FVector(0.f, 0.f, 60.f));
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

void UCombatComponent::PlayFeedback(const FOutcomeFeedback& Feedback, UCombatComponent* Other, const FVector& Location)
{
	AOutcomeFlash::Spawn(GetWorld(), Location, Feedback.FlashColor, Feedback.FlashSize * DuelDebug::FlashScale());

	ApplyHitstop(Feedback.Hitstop);
	if (Other)
	{
		Other->ApplyHitstop(Feedback.Hitstop);
	}

	if (Feedback.Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Feedback.Sound, Location, 1.f, FMath::FRandRange(0.95f, 1.05f));
	}

	const float Shake = Feedback.ShakeScale * DuelDebug::ShakeScale();
	if (Shake > 0.f)
	{
		if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
		{
			PlayerController->ClientStartCameraShake(UDuelHitCameraShake::StaticClass(), Shake);
		}
	}
}

void UCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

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

	const bool bAttackBlocksRegen = !D.bRegenWhileAttacking && StateTags.HasTagExact(DuelTags::State_Attacking);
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
