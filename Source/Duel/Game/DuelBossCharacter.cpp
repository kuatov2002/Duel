#include "Game/DuelBossCharacter.h"
#include "Algo/Count.h"
#include "Animation/AnimInstance.h"
#include "Combat/ActionData.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelSettings.h"
#include "Game/FeelCapture.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// How the player's habits are read: presses, attacks and dodges in a recent stretch of time.
	constexpr double HabitWindowSeconds = 3.0;
	constexpr int32 GuardSpamPresses = 4;
	constexpr int32 AttackSpamCount = 4;
	constexpr int32 DodgeSpamCount = 3;
	constexpr double TurtleSeconds = 2.5;
	// A heal is punished only when the boss can see it from where it stands.
	constexpr float HealPunishDistance = 1200.f;
	// The perilous signal: red on the blade for this long from the start of the wind-up.
	constexpr double PerilousSignalSeconds = 0.6;

	void Prune(TArray<double>& Times, double Now)
	{
		Times.RemoveAll([Now](double T) { return Now - T > HabitWindowSeconds; });
	}
}

ADuelBossCharacter::ADuelBossCharacter()
{
	// The boss turns by its own rules (tracking windows), never by a controller.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	// No controller possesses it, and root motion still has to move the capsule.
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
}

UCombatantData* ADuelBossCharacter::LoadDefaultData() const
{
	return UDuelSettings::Get().SwordBossData.LoadSynchronous();
}

void ADuelBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	int32 Seed = RandomSeed;
	FParse::Value(FCommandLine::Get(), TEXT("BotSeed="), Seed);
	Random.Initialize(Seed != 0 ? Seed : static_cast<int32>(FPlatformTime::Cycles64()));
	bPassive |= FParse::Param(FCommandLine::Get(), TEXT("BossPassive"));
	FParse::Value(FCommandLine::Get(), TEXT("BossOpening="), OpeningSeconds);

	SpawnTransform = GetActorTransform();
	FightStartTime = GetWorld()->GetTimeSeconds();
	Combat->OnReset.AddWeakLambda(this, [this]()
	{
		SetActorTransform(SpawnTransform);
		Phase = 1;
		FightStartTime = GetWorld()->GetTimeSeconds();
		RecentAttacks.Reset();
		RecentBlows.Reset();
		++NumRestarts;
		LastStruckTime = -1.e9;
		bStepBackPending = false;
		bFromDistance = false;
		bBreathing = false;
		BodyBlows = 0;
		bEvadePending = false;
		PhaseIntroUntil = 0.0;
		bPhaseOpenerPending = false;
		PlannedLink = nullptr;
		SeamTime = -1.f;
		Combat->bSeriesGoesOn = false;
		SetPerilousSignal(false);
		RestartPause();
	});
	Combat->OnLifeLost.AddWeakLambda(this, [this]()
	{
		// The second life is the second phase, and a different fighter (DECISIONS, D63): it no longer
		// stands on guard, it steps out of blows instead of turning them away, and its series run longer.
		// It gets up unhurt and unhurried, and always opens the same way.
		Phase = 2;
		SetPerilousSignal(false);
		RestartPause();
		const UAnimMontage* GetUp = Combat->GetData().LifeLostMontage;
		PhaseIntroUntil = GetWorld()->GetTimeSeconds() + (GetUp ? GetUp->GetPlayLength() : 0.f) + 0.3;
		Combat->StateTags.AddTag(DuelTags::State_Invulnerable);
		bPhaseOpenerPending = Combat->GetData().PhaseOpener != nullptr;
		BodyBlows = 0;
		bEvadePending = false;
	});
	Combat->OnHitResolved.AddUObject(this, &ADuelBossCharacter::HandleHitTaken);
	Combat->OnDied.AddWeakLambda(this, [this]()
	{
		SetPerilousSignal(false);
		if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
		{
			GameMode->NotifyFightOver(true);
		}
	});
	RestartPause();
}

AActor* ADuelBossCharacter::FindTarget() const
{
	AActor* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UCombatComponent* Other = *It != this ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		const double DistSq = FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation());
		if (Other && !Other->IsDead() && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

void ADuelBossCharacter::WatchTarget(UCombatComponent* TargetCombat)
{
	if (!TargetCombat || WatchedTarget == TargetCombat)
	{
		return;
	}
	WatchedTarget = TargetCombat;
	TargetCombat->OnGuardPressed.AddWeakLambda(this, [this]() { GuardPressTimes.Add(GetWorld()->GetTimeSeconds()); });
	TargetCombat->OnHitResolved.AddWeakLambda(this, [this](const FHitResolution& Resolution)
	{
		// What the opponent did with the blow: the series reads it at its next cut.
		BlowSerial = AttackSerial;
		RecentBlows.Add(Resolution.Outcome);
		if (RecentBlows.Num() > 3)
		{
			RecentBlows.RemoveAt(0);
		}
	});
	TargetCombat->OnActionStarted.AddWeakLambda(this, [this](const UActionData* Action)
	{
		if (!Action)
		{
			return;
		}
		const double Now = GetWorld()->GetTimeSeconds();
		if (Action->HealFraction > 0.f)
		{
			bTargetHealing = true;
		}
		else if (Action->StateTag.ToString().Contains(TEXT("Attack")))
		{
			TargetAttackTimes.Add(Now);
		}
		else if (Action->StateTag.ToString().Contains(TEXT("Dodg")))
		{
			TargetDodgeTimes.Add(Now);
		}
	});
}

bool ADuelBossCharacter::IsUnderPressure() const
{
	return GetWorld()->GetTimeSeconds() - LastStruckTime < PressureSeconds;
}

bool ADuelBossCharacter::IsWorn() const
{
	return Combat->GetPosture() >= WornPosture * Combat->GetData().MaxPosture;
}

bool ADuelBossCharacter::HasRoom(const FVector& Direction, float Room) const
{
	FHitResult Hit;
	const FVector From = GetActorLocation();
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, From + Direction.GetSafeNormal2D() * Room, ECC_WorldStatic, FCollisionQueryParams(NAME_None, false, this));
}

bool ADuelBossCharacter::HasRoomBehind() const
{
	return HasRoom(-GetActorForwardVector(), StepBackRoom);
}

bool ADuelBossCharacter::Evade()
{
	const UCombatantData& D = Combat->GetData();
	TArray<const UActionData*, TInlineAllocator<3>> Ways;
	if (D.Sidesteps.IsValidIndex(0) && D.Sidesteps[0] && HasRoom(-GetActorRightVector(), StepBackRoom))
	{
		Ways.Add(D.Sidesteps[0]);
	}
	if (D.Sidesteps.IsValidIndex(1) && D.Sidesteps[1] && HasRoom(GetActorRightVector(), StepBackRoom))
	{
		Ways.Add(D.Sidesteps[1]);
	}
	if (D.StepBackAction && HasRoomBehind())
	{
		Ways.Add(D.StepBackAction);
	}
	if (Ways.Num() == 0)
	{
		return false;
	}
	bFromDistance = true;
	bBreathing = false;
	++AnswerCounts[1];
	Combat->SetMoveIntent(FVector2D::ZeroVector);
	Combat->HoldGuard(false);
	Combat->StartAction(Ways[Random.RandHelper(Ways.Num())]);
	return true;
}

void ADuelBossCharacter::RestartPause()
{
	const float Scale = Phase >= 2 ? Phase2PauseScale : 1.f;
	PauseLeft = Random.FRandRange(IdleTimeMin, FMath::Max(IdleTimeMin, IdleTimeMax)) * Scale;
}

void ADuelBossCharacter::HandleHitTaken(const FHitResolution& Resolution)
{
	if (Resolution.AttackId == CounterAttackId && Resolution.Outcome == EHitOutcome::Hit && !Combat->IsDead())
	{
		// Countered in the middle of a thrust (the mikiri): the lunge is stopped and posture takes the blow.
		Combat->AddPosture(CounterPosture, true);
		if (!Combat->IsPostureBroken() && Combat->GetData().RepelledAction)
		{
			Combat->EndAction();
			Combat->StartAction(Combat->GetData().RepelledAction, FVector2D(0.f, 1.f));
		}
		SetPerilousSignal(false);
		return;
	}
	if (Phase >= 2 && Resolution.Outcome == EHitOutcome::Hit && !Combat->StateTags.HasTagExact(DuelTags::State_SuperArmor))
	{
		// The second phase has no guard to count blows on: it counts the ones that land, and steps
		// out after as many as the first phase turned away (fewer while its posture is whole).
		BodyBlows = GetWorld()->GetTimeSeconds() - LastStruckTime > Combat->GetData().HitStreakResetSeconds ? 1 : BodyBlows + 1;
		bEvadePending = BodyBlows >= (IsWorn() ? BlowsBeforeAnswerWorn : BlowsBeforeAnswer);
	}
	if (Resolution.Outcome != EHitOutcome::Avoided)
	{
		LastStruckTime = GetWorld()->GetTimeSeconds();
	}
	if (Resolution.bAutoDeflected)
	{
		// Turn taking (REFERENCE_SPEC, E): having deflected by rule, the boss answers at once, and
		// in one of two ways the player can tell apart at a glance (RESEARCH, 6): the quick blow, or
		// the leap back that lets a worn posture breathe and makes room for a lunge.
		PauseLeft = CounterDelay;
		bStepBackPending = Combat->GetData().StepBackAction && HasRoomBehind() && (IsWorn() || Random.FRand() < StepBackChance);
		bCounterPending = !bStepBackPending;
		bBreathing = bStepBackPending && IsWorn();
		++AnswerCounts[bStepBackPending ? 1 : 0];
	}
}

const FBossAttackRule* ADuelBossCharacter::FindRule(const UActionData* Action) const
{
	for (const FBossAttackRule& Rule : Combat->GetData().AttackRules)
	{
		if (Rule.Action == Action)
		{
			return &Rule;
		}
	}
	return nullptr;
}

const UActionData* ADuelBossCharacter::PickAttack(float Distance, float Angle)
{
	const UCombatantData& D = Combat->GetData();
	if (bPhaseOpenerPending && D.PhaseOpener)
	{
		return D.PhaseOpener;
	}
	const FName Forced = DuelDebug::BossAttackForce();
	if (!Forced.IsNone())
	{
		for (const UActionData* Attack : D.AttackSet)
		{
			if (Attack && Attack->Hit.AttackId == Forced)
			{
				return Attack;
			}
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bOpening = IsOpening();
	const UCombatComponent* Target = WatchedTarget.Get();
	Prune(GuardPressTimes, Now);
	Prune(TargetAttackTimes, Now);
	Prune(TargetDodgeTimes, Now);
	const bool bTurtle = TargetGuardSince >= 0.0 && Now - TargetGuardSince > TurtleSeconds;
	const bool bGuardSpam = GuardPressTimes.Num() >= GuardSpamPresses;
	const bool bDodgeSpam = TargetDodgeTimes.Num() >= DodgeSpamCount;
	const bool bHealing = bTargetHealing;

	struct FCandidate { const FBossAttackRule* Rule; float Weight; };
	TArray<FCandidate, TInlineAllocator<16>> Candidates;
	float Total = 0.f;
	for (const FBossAttackRule& Rule : D.AttackRules)
	{
		if (!Rule.Action || (Rule.Phase != 0 && Rule.Phase != Phase) || Rule.bCounter != bCounterPending || (bOpening && !Rule.bOpening && !Rule.bCounter))
		{
			continue;
		}
		if (Distance < Rule.MinRange || Distance > Rule.MaxRange || Angle > Rule.MaxAngle)
		{
			continue;
		}
		float Weight = Rule.Weight;
		// Never the same attack twice in a row; one used twice in the last four is rarer still.
		// The counter is exempt: it is the same blow every time, and that is the point of it.
		if (RecentAttacks.Num() > 0 && RecentAttacks.Last() == Rule.Action && !Rule.bCounter)
		{
			continue;
		}
		const int32 Uses = Algo::Count(RecentAttacks, Rule.Action.Get());
		Weight /= 1.f + 2.f * Uses;
		// The player's habits, answered (CombatDesign 9.4).
		if ((bHealing || bFromDistance) && Rule.bCloser) { Weight *= 8.f; }
		if (bTurtle && Rule.bGuardBreaker) { Weight *= 6.f; }
		if ((bGuardSpam || bDodgeSpam) && Rule.bDelayed) { Weight *= 5.f; }
		Candidates.Add({ &Rule, Weight });
		Total += Weight;
	}
	if (Candidates.Num() == 0)
	{
		// No rules at all (old data): any attack but the last.
		if (D.AttackRules.Num() == 0)
		{
			TArray<const UActionData*> Any;
			for (const UActionData* Attack : D.AttackSet)
			{
				if (Attack && (RecentAttacks.Num() == 0 || Attack != RecentAttacks.Last() || D.AttackSet.Num() == 1))
				{
					Any.Add(Attack);
				}
			}
			return Any.Num() > 0 ? Any[Random.RandHelper(Any.Num())] : nullptr;
		}
		return nullptr;
	}
	float Roll = Random.FRand() * Total;
	for (const FCandidate& Candidate : Candidates)
	{
		Roll -= Candidate.Weight;
		if (Roll <= 0.f)
		{
			return Candidate.Rule->Action;
		}
	}
	return Candidates.Last().Rule->Action;
}

bool ADuelBossCharacter::IsAttack(const UActionData* Action) const
{
	const UCombatantData& D = Combat->GetData();
	return Action && (D.AttackSet.Contains(Action) || D.LeadIns.Contains(Action));
}

float ADuelBossCharacter::ActionElapsed() const
{
	const UActionData* Action = Combat->GetCurrentAction();
	const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	return Action && Anim ? (Anim->Montage_GetPosition(Action->Montage) - Action->MontageStartTime) / Action->PlayRate : 0.f;
}

void ADuelBossCharacter::WaysOutOf(const UActionData* Attack, TArray<const FBossLink*, TInlineAllocator<8>>& Out) const
{
	for (const FBossLink& Link : Combat->GetData().Links)
	{
		if (Link.From == Attack && Link.To && (Link.Phase == 0 || Link.Phase == Phase))
		{
			Out.Add(&Link);
		}
	}
}

const FBossLink* ADuelBossCharacter::PickByWeight(const TArray<const FBossLink*, TInlineAllocator<8>>& Ways, const TArray<float, TInlineAllocator<8>>& Weights, FRandomStream& Random)
{
	float Total = 0.f;
	for (const float Weight : Weights)
	{
		Total += Weight;
	}
	if (Total <= 0.f)
	{
		return nullptr;
	}
	float Roll = Random.FRand() * Total;
	for (int32 Index = 0; Index < Ways.Num(); ++Index)
	{
		if (Weights[Index] > 0.f && (Roll -= Weights[Index]) <= 0.f)
		{
			return Ways[Index];
		}
	}
	return Ways.Last();
}

bool ADuelBossCharacter::IsOpening() const
{
	// Once per session: a player who has died knows the two blows it teaches (RESEARCH, 42).
	return NumRestarts == 0 && GetWorld()->GetTimeSeconds() - FightStartTime < OpeningSeconds;
}

bool ADuelBossCharacter::IsTargetPassive() const
{
	const bool bTurtle = TargetGuardSince >= 0.0 && GetWorld()->GetTimeSeconds() - TargetGuardSince > TurtleSeconds;
	return bTurtle || Algo::Count(RecentBlows, EHitOutcome::Guard) >= 2;
}

ADuelBossCharacter::EBlow ADuelBossCharacter::LastBlow() const
{
	if (BlowSerial != AttackSerial || RecentBlows.Num() == 0)
	{
		return EBlow::Evaded;
	}
	switch (RecentBlows.Last())
	{
	case EHitOutcome::PerfectDeflect:
	case EHitOutcome::LateDeflect: return EBlow::Deflected;
	case EHitOutcome::Guard: return EBlow::Guarded;
	case EHitOutcome::Hit: return EBlow::Landed;
	default: return EBlow::Evaded;
	}
}

bool ADuelBossCharacter::RollGoOn()
{
	// The opening teaches single blows; after it every blow that can be followed is a question.
	if (IsOpening() || ChainLength >= MaxChainLength)
	{
		return false;
	}
	float GoOn = (Phase >= 2 ? ChainChancePhase2 : ChainChance) * FMath::Pow(ChainDecay, FMath::Max(0, ChainLength - 1));
	// Against a guard that only holds the boss keeps coming; with its own posture worn it cuts its series short.
	GoOn += IsTargetPassive() ? PassiveChainBonus : 0.f;
	GoOn -= Combat->GetPosture() >= WornPosture * Combat->GetData().MaxPosture ? WornChainPenalty : 0.f;
	return Random.FRand() < FMath::Clamp(GoOn, 0.f, 0.95f);
}

const FBossLink* ADuelBossCharacter::ChooseWay(float Distance)
{
	const EBlow Blow = LastBlow();
	const UCombatComponent* Target = WatchedTarget.Get();
	bool bOn = bGoesOn;
	if (!bOn && (Blow == EBlow::Guarded || Blow == EBlow::Landed) && ChainLength < MaxChainLength && !IsOpening())
	{
		// The boss meant this blow to be its last, and a deflect would have thrown it back. A block did
		// not, and neither did taking the blow: the turn is still the boss's, and it may press on.
		const bool bNearBreak = Target && Target->GetPosture() >= 0.6f * Target->GetData().MaxPosture;
		bOn = Random.FRand() < (bNearBreak ? PressChanceNearBreak : PressChance);
	}
	++CutCounts[static_cast<int32>(Blow)][bOn ? 0 : 1];
	if (!bOn)
	{
		return nullptr;
	}
	TArray<const FBossLink*, TInlineAllocator<8>> Ways;
	WaysOutOf(SeriesAttack, Ways);
	const bool bInReach = Distance <= ChainReach * GetActorScale3D().X;
	const bool bVariety = Phase >= 2 || GetWorld()->GetTimeSeconds() - FightStartTime > VarietySeconds;
	const bool bPressed = Blow == EBlow::Guarded || IsTargetPassive();
	TArray<float, TInlineAllocator<8>> Weights;
	for (const FBossLink* Way : Ways)
	{
		float Weight = Way->Weight;
		// An opponent who stepped out of the series is followed only by a blow that covers the ground.
		Weight *= bInReach || Way->bChase ? 1.f : 0.f;
		// The links that go through a guard: at once against a guard that only holds, otherwise not
		// until the player has had time to learn the series they break.
		Weight *= !Way->bPress ? 1.f : bPressed ? 3.f : bVariety ? 1.f : 0.f;
		Weights.Add(Weight);
	}
	return PickByWeight(Ways, Weights, Random);
}

void ADuelBossCharacter::StartAttack(const UActionData* Attack, bool bChained)
{
	TArray<FVector2f> Windows;
	Attack->GetHitWindows(Windows);
	StrikeTimes.Reset();
	StrikeEnds.Reset();
	for (const FVector2f& Window : Windows)
	{
		StrikeTimes.Add((Window.X + Window.Y) * 0.5f);
		StrikeEnds.Add(Window.Y);
	}
	++AttackSerial;
	bCounterPending = false;
	bFromDistance = false;
	bPhaseOpenerPending = false;
	BodyBlows = 0;
	bEvadePending = false;
	bTargetHealing = false;
	if (!bChained)
	{
		ChainLength = 0;
		RecentAttacks.Add(Attack);
		if (RecentAttacks.Num() > 4)
		{
			RecentAttacks.RemoveAt(0);
		}
	}
	ChainLength += StrikeTimes.Num() > 0 ? 1 : 0;
	Combat->SetMoveIntent(FVector2D::ZeroVector);
	Combat->HoldGuard(false);
	Combat->StartAction(Attack);

	// Whether the boss means this blow to be its last is settled before it lands: a last blow deflected
	// throws the boss back, one in the middle of a series does not (UContactFeedbackComponent::React).
	// Which way it goes on is settled at the cut, by what the blow did (ChooseWay).
	SeriesAttack = Attack;
	PlannedLink = nullptr;
	SeamTime = -1.f;
	bGoesOn = false;
	OpenAfter = 0.f;
	TArray<const FBossLink*, TInlineAllocator<8>> Ways;
	WaysOutOf(Attack, Ways);
	if (Ways.Num() > 0)
	{
		SeamTime = Ways[0]->At;
		// A little past the cut: by then a watching player has seen that no new wind-up began.
		OpenAfter = SeamTime + 0.1f;
		TArray<float, TInlineAllocator<8>> Certain;
		for (const FBossLink* Way : Ways)
		{
			Certain.Add(Way->bCertain ? Way->Weight : 0.f);
		}
		// A lead-in is nothing without what it leads to: its way on is fixed now, and the signal with it.
		PlannedLink = PickByWeight(Ways, Certain, Random);
		bGoesOn = PlannedLink ? true : RollGoOn();
	}
	Combat->bSeriesGoesOn = bGoesOn;
	// The signal comes with the wind-up; for a blow released out of a hold, with the hold.
	const bool bLeadsToPerilous = StrikeTimes.Num() == 0 && PlannedLink && PlannedLink->To->Hit.PerilousType != EPerilousType::None;
	if (Attack->Hit.PerilousType != EPerilousType::None || bLeadsToPerilous)
	{
		SetPerilousSignal(true);
	}
	if (AFeelCapture* Capture = AFeelCapture::Get(GetWorld()))
	{
		Capture->AddEvent(TEXT("boss_attack"), FString::Printf(TEXT("%s phase=%d perilous=%d"), *Attack->Hit.AttackId.ToString(), Phase, static_cast<int32>(Attack->Hit.PerilousType)));
	}
}

void ADuelBossCharacter::SetPerilousSignal(bool bOn)
{
	const UCombatantData& D = Combat->GetData();
	if (bOn)
	{
		// Red on the blade and a sound, no icon (REFERENCE_SPEC, F).
		WeaponMesh->SetOverlayMaterial(D.PerilousOverlay);
		if (D.PerilousSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, D.PerilousSound, WeaponMesh->GetComponentLocation());
		}
		PerilousSignalUntil = GetWorld()->GetTimeSeconds() + PerilousSignalSeconds;
	}
	else
	{
		WeaponMesh->SetOverlayMaterial(nullptr);
		PerilousSignalUntil = 0.0;
	}
}

bool ADuelBossCharacter::IsThrustIncoming() const
{
	const UActionData* Action = Combat->GetCurrentAction();
	if (!Action || Action->Hit.PerilousType != EPerilousType::Thrust)
	{
		return false;
	}
	FBossTelegraph Telegraph;
	GetTelegraph(Telegraph);
	return !Telegraph.bRecovering;
}

void ADuelBossCharacter::GetTelegraph(FBossTelegraph& Out) const
{
	Out = FBossTelegraph();
	Out.AttackSerial = AttackSerial;
	Out.bGuarding = Combat->IsGuardHeld();
	const UActionData* Action = Combat->GetCurrentAction();
	if (!Action)
	{
		return;
	}
	if (Action == Combat->GetData().StepBackAction || Combat->GetData().Sidesteps.Contains(Action))
	{
		// Leaping away: neither attacking nor open.
		return;
	}
	if (!IsAttack(Action))
	{
		// Thrown back or staggered: open.
		Out.bRecovering = true;
		return;
	}
	Out.Perilous = Action->Hit.PerilousType;
	const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	Out.Elapsed = Anim ? (Anim->Montage_GetPosition(Action->Montage) - Action->MontageStartTime) / Action->PlayRate : 0.f;
	Out.StrikeTimes = StrikeTimes;
	while (Out.NextStrike < StrikeEnds.Num() && Out.Elapsed > StrikeEnds[Out.NextStrike])
	{
		++Out.NextStrike;
	}
	// Open once its blow is thrown and the moment it could have gone on has passed. A lead-in is never open.
	Out.bRecovering = StrikeEnds.Num() > 0 && Out.NextStrike == StrikeEnds.Num() && Out.Elapsed >= OpenAfter;
}

void ADuelBossCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const double Now = GetWorld()->GetTimeSeconds();
	if (PerilousSignalUntil > 0.0 && Now > PerilousSignalUntil)
	{
		SetPerilousSignal(false);
	}
	if (const UActionData* Current = Combat->GetCurrentAction())
	{
		AttackSeconds.FindOrAdd(Current->Hit.AttackId) += DeltaTime;
	}

	AActor* Target = FindTarget();
	if (!Target || Combat->IsDead() || Combat->IsPostureBroken())
	{
		Combat->SetMoveIntent(FVector2D::ZeroVector);
		bWasActing = true; // getting up counts as the end of an action: a fresh pause follows
		return;
	}
	UCombatComponent* TargetCombat = Target->FindComponentByClass<UCombatComponent>();
	WatchTarget(TargetCombat);
	if (TargetCombat)
	{
		const bool bGuarding = TargetCombat->IsGuardHeld();
		TargetGuardSince = bGuarding ? (TargetGuardSince < 0.0 ? Now : TargetGuardSince) : -1.0;
	}
	if (PhaseIntroUntil > 0.0)
	{
		if (Now < PhaseIntroUntil)
		{
			// On the floor and getting up: nothing reaches it, and it does nothing.
			Combat->SetMoveIntent(FVector2D::ZeroVector);
			Combat->HoldGuard(false);
			bWasActing = true;
			return;
		}
		PhaseIntroUntil = 0.0;
		Combat->StateTags.RemoveTag(DuelTags::State_Invulnerable);
	}
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const float Distance = ToTarget.Size2D();
	if (bEvadePending && !Combat->StateTags.HasTagExact(DuelTags::State_SuperArmor))
	{
		// Out of the recovery it was being punished in, or out of the stance: the blow after this one meets air.
		bEvadePending = false;
		BodyBlows = 0;
		if (Evade())
		{
			SeamTime = -1.f;
			PlannedLink = nullptr;
			Combat->bSeriesGoesOn = false;
			return;
		}
	}
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToTarget.GetSafeNormal2D()), -1.0, 1.0)));

	if (SeamTime >= 0.f && Combat->GetCurrentAction() != SeriesAttack)
	{
		// Thrown back, broken or cut short: the series is over.
		CutCounts[static_cast<int32>(LastBlow())][1] += PlannedLink ? 0 : 1;
		SeamTime = -1.f;
		PlannedLink = nullptr;
		Combat->bSeriesGoesOn = false;
	}
	if (SeamTime >= 0.f && ActionElapsed() >= SeamTime)
	{
		const FBossLink* Way = PlannedLink ? PlannedLink : ChooseWay(Distance);
		SeamTime = -1.f;
		PlannedLink = nullptr;
		Combat->bSeriesGoesOn = false;
		if (Way)
		{
			StartAttack(Way->To, true);
		}
	}

	if (Combat->IsActionActive())
	{
		// Inside an action its tracking windows decide how fast the boss may turn (section 9.3):
		// zero on active frames.
		bWasActing = true;
		Combat->SetMoveIntent(FVector2D::ZeroVector);
		TurnTowards(ToTarget, Combat->GetTrackingRate(), DeltaTime);
		return;
	}
	if (bWasActing)
	{
		bWasActing = false;
		if (!bCounterPending && !bStepBackPending)
		{
			RestartPause();
		}
		if (bPhaseOpenerPending)
		{
			PauseLeft = PressureAnswerDelay;
		}
		if (bFromDistance)
		{
			// The room it made is used at once (RESEARCH, 27), unless it was made to breathe: then the
			// boss stays out, and whether its posture runs down is up to the player (RESEARCH, 21).
			PauseLeft = bBreathing ? BreatherSeconds : FMath::Min(PauseLeft, PressureAnswerDelay);
			bBreathing = false;
		}
	}
	TurnTowards(ToTarget, IdleTurnRate, DeltaTime);

	// Punish (section 9.4): the moment the opponent's guard breaks, or it starts to heal, stop waiting.
	const bool bTargetBroken = TargetCombat && TargetCombat->IsPostureBroken();
	if (bTargetBroken && !bTargetWasBroken)
	{
		PauseLeft = FMath::Min(PauseLeft, CounterDelay);
	}
	bTargetWasBroken = bTargetBroken;
	if (bTargetHealing && Distance < HealPunishDistance)
	{
		PauseLeft = FMath::Min(PauseLeft, CounterDelay);
	}
	PauseLeft -= DeltaTime;
	// Under the opponent's blade the boss holds its guard and waits for the blow it can turn away:
	// pressing it keeps the turn, and the moment the pressure stops the turn is the boss's.
	Combat->SetAutoDeflectAfterHits(Phase >= 2 ? 0 : IsWorn() ? BlowsBeforeAnswerWorn : BlowsBeforeAnswer);
	if (bCounterPending && Now - LastStruckTime > 1.5)
	{
		// The opponent got away before the answer could reach it.
		bCounterPending = false;
		RestartPause();
	}
	if (IsUnderPressure() && !bCounterPending && !bStepBackPending)
	{
		PauseLeft = FMath::Max(PauseLeft, PressureAnswerDelay);
		StrafeUntil = Now;
	}
	if (bStepBackPending && PauseLeft <= 0.f)
	{
		bStepBackPending = false;
		bFromDistance = true;
		Combat->SetMoveIntent(FVector2D::ZeroVector);
		Combat->HoldGuard(false);
		Combat->StartAction(Combat->GetData().StepBackAction);
		return;
	}

	// Movement: close in when far; inside reach, stand on guard or circle (the clips carry the travel).
	FVector2D Intent = FVector2D::ZeroVector;
	// Having leapt back it holds the distance it made until its next attack.
	if (Distance > EngageDistance * GetActorScale3D().X * 0.85f && !(bTargetHealing && PauseLeft <= 0.f) && !(bFromDistance && PauseLeft > 0.f))
	{
		Intent = FVector2D(0.f, 1.f);
	}
	else if (PauseLeft > 0.6f && Now >= NextStrafeDecision)
	{
		// Half the waits are spent circling a few steps, the rest standing on guard.
		NextStrafeDecision = Now + Random.FRandRange(1.f, 2.f);
		StrafeUntil = Random.FRand() < 0.5f ? Now + Random.FRandRange(0.8f, 1.5f) : Now;
		StrafeSide = Random.FRand() < 0.5f ? -1.f : 1.f;
	}
	if (Intent.IsZero() && Now < StrafeUntil && PauseLeft > 0.4f)
	{
		Intent = FVector2D(StrafeSide, 0.f);
	}
	Combat->SetMoveIntent(Intent);
	// Standing still between attacks the boss of the first phase guards: a blow on its guard is a blow
	// on steel. The second phase lowers the guard: every blow reaches the body, and is answered by a step.
	Combat->HoldGuard(Intent.IsZero() && Phase < 2);

	if (PauseLeft <= 0.f && (!bPassive || bCounterPending))
	{
		if (const UActionData* Attack = PickAttack(Distance / GetActorScale3D().X, Angle))
		{
			AnswerCounts[2] += IsUnderPressure() && !bCounterPending ? 1 : 0;
			StartAttack(Attack);
		}
		else if (Distance <= EngageDistance)
		{
			// Nothing reaches from here: step in.
			Combat->SetMoveIntent(FVector2D(0.f, 1.f));
			Combat->HoldGuard(false);
		}
	}
}
