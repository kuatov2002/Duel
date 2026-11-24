#include "Greybox/GreyboxBoss.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/ContactFeedbackComponent.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Combat/WeaponTraceComponent.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelSettings.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float BrokenRoll = 80.f; // toppled sideways while posture is broken
	constexpr float DeadRoll = 90.f;

	const FLinearColor BodyColor(0.75f, 0.2f, 0.15f);
	// No prompt on screen for the deathblow: the open boss itself glows (section 2.8).
	const FLinearColor OpenColor(6.f, 4.5f, 1.f);
	const FLinearColor DeadColor(0.08f, 0.08f, 0.08f);

	// Being struck: the cube is knocked back and springs home, and its body flashes. Timed on
	// the cube's own clock, so both hold still through the hitstop and release after it.
	const FLinearColor StruckColor(8.f, 8.f, 8.f);
	constexpr float JoltSeconds = 0.18f;
	constexpr float JoltFlashSeconds = 0.04f; // plus the hitstop: 4 to 6 frames on screen
	constexpr float JoltOnHitCm = 22.f;
	constexpr float JoltOnGuardCm = 9.f;

	/** Pose of strike number Index; odd strikes of an alternating attack are mirrored. */
	FRotator SidedPose(const FGreyboxAttack& Attack, const FRotator& Pose, int32 Index)
	{
		const float Side = (Attack.bAlternateSides && Index % 2 == 1) ? -1.f : 1.f;
		return FRotator(Pose.Pitch, Pose.Yaw * Side, Pose.Roll * Side);
	}
}

AGreyboxBoss::AGreyboxBoss()
{
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	TiltPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TiltPivot"));
	TiltPivot->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(TiltPivot);
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetMaterial(0, ShapeMaterial.Object);
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	Mesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 2.6f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	Body->SetBoxExtent(FVector(60.f, 60.f, 130.f));
	Body->SetCollisionProfileName(TEXT("Pawn"));
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	// The box is also the cube's hurtbox for the player's weapon.
	Body->SetCollisionResponseToChannel(ECC_Weapon, ECR_Block);

	Combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
	CreateDefaultSubobject<UContactFeedbackComponent>(TEXT("ContactFeedback"));

	// A1 from section 9.1: three quick cuts, announced 450 ms ahead, swinging from alternate sides.
	FGreyboxAttack& Series = Attacks.AddDefaulted_GetRef();
	Series.Id = TEXT("A1_Series");
	Series.StrikeTimes = { 0.45f, 0.85f, 1.25f };
	Series.Recovery = 0.8f;
	Series.Hit.Damage = 15.f;
	Series.WindUpPose = FRotator(12.f, 0.f, 28.f);
	Series.StrikePose = FRotator(-25.f, 0.f, -22.f);
	Series.bAlternateSides = true;

	// A2: one heavy overhead, announced 600 ms ahead. Guarding it costs extra posture.
	FGreyboxAttack& Overhead = Attacks.AddDefaulted_GetRef();
	Overhead.Id = TEXT("A2_Overhead");
	Overhead.StrikeTimes = { 0.6f };
	Overhead.Recovery = 0.9f;
	Overhead.Hit.Damage = 30.f;
	Overhead.Hit.bHeavy = true;
	Overhead.WindUpPose = FRotator(38.f, 0.f, 0.f);
	Overhead.StrikePose = FRotator(-45.f, 0.f, 0.f);
}

void AGreyboxBoss::BeginPlay()
{
	if (!Combat->Data)
	{
		Combat->Data = UDuelSettings::Get().BossData.LoadSynchronous();
	}
	Super::BeginPlay();

	BodyMaterial = Mesh->CreateAndSetMaterialInstanceDynamic(0);

	int32 Seed = RandomSeed;
	FParse::Value(FCommandLine::Get(), TEXT("BotSeed="), Seed);
	Random.Initialize(Seed != 0 ? Seed : static_cast<int32>(FPlatformTime::Cycles64()));

	SpawnTransform = GetActorTransform();
	Combat->OnReset.AddUObject(this, &AGreyboxBoss::HandleCombatReset);
	Combat->OnLifeLost.AddUObject(this, &AGreyboxBoss::HandleLifeLost);
	Combat->OnHitResolved.AddUObject(this, &AGreyboxBoss::HandleHitTaken);
	Combat->OnDied.AddWeakLambda(this, [this]()
	{
		if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
		{
			GameMode->NotifyFightOver();
		}
	});
	EnterIdle();
	UpdatePose();
}

void AGreyboxBoss::HandleLifeLost()
{
	// Phase 2: the same attacks with shorter pauses. No new mechanics (section 9.5).
	bPhaseTwo = true;
	EnterIdle();
}

void AGreyboxBoss::HandleHitTaken(const FHitResolution& Resolution)
{
	bCounterPending |= Resolution.bAutoDeflected;

	// Visible on every blow that lands, super armor or not: the armor keeps the attack going,
	// it must not make the hit look like a miss.
	const bool bBody = Resolution.Outcome == EHitOutcome::Hit;
	if (bBody || Resolution.Outcome == EHitOutcome::Guard)
	{
		const AActor* Attacker = FindTarget();
		const FVector Away = Attacker ? (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D() : -GetActorForwardVector();
		JoltOffset = GetActorTransform().InverseTransformVectorNoScale(Away) * (bBody ? JoltOnHitCm : JoltOnGuardCm);
		JoltTime = 0.f;
		bJoltFlash = bBody;
	}
}

float AGreyboxBoss::GetJoltDistance() const
{
	return TiltPivot->GetRelativeLocation().Size();
}

float AGreyboxBoss::RecoveryDuration() const
{
	const FGreyboxAttack* Attack = CurrentAttack();
	return (Attack ? Attack->Recovery : 0.f) + ExtraRecovery;
}

void AGreyboxBoss::HandleCombatReset()
{
	bPhaseTwo = false;
	bCounterPending = false;
	JoltTime = JoltSeconds;
	SetActorTransform(SpawnTransform);
	EnterIdle();
	UpdatePose();
}

void AGreyboxBoss::GetTelegraph(FBossTelegraph& Out) const
{
	Out = FBossTelegraph();
	Out.AttackSerial = AttackSerial;
	Out.NextStrike = NextStrike;
	Out.Elapsed = PhaseTime;
	Out.bRecovering = Phase == EGreyboxPhase::Recovery;
	if (const FGreyboxAttack* Attack = Phase == EGreyboxPhase::Attacking ? CurrentAttack() : nullptr)
	{
		Out.StrikeTimes.Append(Attack->StrikeTimes);
	}
}

const FGreyboxAttack* AGreyboxBoss::CurrentAttack() const
{
	return Attacks.IsValidIndex(AttackIndex) ? &Attacks[AttackIndex] : nullptr;
}

bool AGreyboxBoss::IsStrikeActive() const
{
	const FGreyboxAttack* Attack = CurrentAttack();
	return Phase == EGreyboxPhase::Attacking && Attack && NextStrike > 0 && PhaseTime < Attack->StrikeTimes[NextStrike - 1] + ActiveTime;
}

float AGreyboxBoss::GetTimeToImpact() const
{
	const FGreyboxAttack* Attack = CurrentAttack();
	if (Phase == EGreyboxPhase::Attacking && Attack && Attack->StrikeTimes.IsValidIndex(NextStrike))
	{
		return Attack->StrikeTimes[NextStrike] - PhaseTime;
	}
	return -1.f;
}

void AGreyboxBoss::EnterIdle()
{
	Phase = EGreyboxPhase::Idle;
	PhaseTime = 0.f;
	AttackIndex = INDEX_NONE;
	NextStrike = 0;
	const float Min = bPhaseTwo ? PhaseTwoIdleTimeMin : IdleTimeMin;
	const float Max = bPhaseTwo ? PhaseTwoIdleTimeMax : IdleTimeMax;
	IdleTime = FMath::Max(0.01f, Random.FRandRange(Min, FMath::Max(Min, Max)));
	ExtraRecovery = 0.f;
	// Posture regenerates only between attacks (section 3).
	Combat->StateTags.RemoveTag(DuelTags::State_Attacking);
	Combat->StateTags.RemoveTag(DuelTags::State_SuperArmor);
	// Between attacks the boss guards. Its body is open only while it recovers from an attack
	// and while it attacks, when a hit trades through its super armor.
	Combat->HoldGuard(true);
}

int32 AGreyboxBoss::PickAttack()
{
	const FName Forced = ForcedAttackId.IsNone() ? DuelDebug::BossAttackForce() : ForcedAttackId;

	TArray<float> Weights;
	float Total = 0.f;
	for (int32 Index = 0; Index < Attacks.Num(); ++Index)
	{
		const FGreyboxAttack& Candidate = Attacks[Index];
		float Weight = Candidate.StrikeTimes.Num() > 0 ? Candidate.Weight : 0.f;
		if (!Forced.IsNone())
		{
			Weight = Candidate.Id == Forced ? Weight : 0.f;
		}
		else if (Index == LastAttackIndex)
		{
			// Anti-repeat from section 9.4: the last attack is much less likely, and never three in a row.
			Weight *= SameAttackStreak >= 2 ? 0.f : 0.3f;
		}
		Weights.Add(Weight);
		Total += Weight;
	}
	if (Total <= 0.f)
	{
		return INDEX_NONE;
	}

	float Roll = Random.FRandRange(0.f, Total);
	for (int32 Index = 0; Index < Weights.Num(); ++Index)
	{
		Roll -= Weights[Index];
		if (Roll <= 0.f && Weights[Index] > 0.f)
		{
			return Index;
		}
	}
	return Weights.FindLastByPredicate([](float Weight) { return Weight > 0.f; });
}

void AGreyboxBoss::BeginAttack()
{
	AttackIndex = PickAttack();
	if (AttackIndex == INDEX_NONE)
	{
		return;
	}
	SameAttackStreak = AttackIndex == LastAttackIndex ? SameAttackStreak + 1 : 1;
	LastAttackIndex = AttackIndex;
	Phase = EGreyboxPhase::Attacking;
	NextStrike = 0;
	++AttackSerial;
	Combat->HoldGuard(false);
	Combat->StateTags.AddTag(DuelTags::State_Attacking);
	// The player's light hits never interrupt an attack (section 4).
	Combat->StateTags.AddTag(DuelTags::State_SuperArmor);
}

void AGreyboxBoss::BeginStrike(float Overshoot)
{
	HitThisSwing.Reset();
	++StrikeSerial;
	// The strike began Overshoot seconds before the end of this frame. Reporting that moment
	// instead of "now" keeps outcomes identical at 30, 60 and 144 fps.
	StrikeTargetsInRange(GetWorld()->GetTimeSeconds() - Overshoot);
}

void AGreyboxBoss::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	JoltTime += DeltaTime;

	if (Combat->IsPostureBroken() || Combat->IsDead())
	{
		// The loop restarts from idle once the cube gets back up.
		if (Phase != EGreyboxPhase::Idle || PhaseTime > 0.f)
		{
			EnterIdle();
		}
		UpdatePose();
		return;
	}

	// Punish (section 9.4): the moment the target's guard breaks, stop waiting and attack.
	// The stagger is longer than a wind-up, so a guard break always costs health.
	const AActor* Target = FindTarget();
	const UCombatComponent* TargetCombat = Target ? Target->FindComponentByClass<UCombatComponent>() : nullptr;
	const bool bTargetBroken = TargetCombat && TargetCombat->IsPostureBroken();
	bPunishPending = bTargetBroken && (bPunishPending || !bTargetWasBroken);
	bTargetWasBroken = bTargetBroken;
	// Turn taking: after deflecting by rule the boss answers at once.
	if (bCounterPending && Phase != EGreyboxPhase::Attacking)
	{
		bCounterPending = false;
		EnterIdle();
		IdleTime = 0.05f;
	}

	// The break usually lands on an active frame; the punish starts as soon as that attack is over.
	if (bPunishPending && Phase != EGreyboxPhase::Attacking)
	{
		bPunishPending = false;
		EnterIdle();
		IdleTime = 0.f;
	}

	// DeltaTime is already scaled by this actor's CustomTimeDilation, so hitstop freezes the swing.
	PhaseTime += DeltaTime;
	for (;;)
	{
		if (Phase == EGreyboxPhase::Idle)
		{
			if (PhaseTime < IdleTime)
			{
				break;
			}
			const float Carry = PhaseTime - IdleTime;
			BeginAttack();
			if (!CurrentAttack())
			{
				EnterIdle();
				break;
			}
			PhaseTime = Carry;
		}
		else if (Phase == EGreyboxPhase::Attacking)
		{
			const FGreyboxAttack& Attack = *CurrentAttack();
			while (Attack.StrikeTimes.IsValidIndex(NextStrike) && PhaseTime >= Attack.StrikeTimes[NextStrike])
			{
				++NextStrike;
				BeginStrike(PhaseTime - Attack.StrikeTimes[NextStrike - 1]);
			}
			const float AttackEnd = Attack.StrikeTimes.Last() + ActiveTime;
			if (NextStrike < Attack.StrikeTimes.Num() || PhaseTime < AttackEnd)
			{
				break;
			}
			PhaseTime -= AttackEnd;
			Phase = EGreyboxPhase::Recovery;
		}
		else
		{
			const float Recovery = RecoveryDuration();
			if (PhaseTime < Recovery)
			{
				break;
			}
			const float Carry = PhaseTime - Recovery;
			EnterIdle();
			PhaseTime = Carry;
		}
	}

	if (IsStrikeActive())
	{
		// Someone who walks into the strike after it opened is hit at the current time.
		StrikeTargetsInRange(GetWorld()->GetTimeSeconds());
	}

	TrackTarget(DeltaTime);
	UpdatePose();

	if (DuelDebug::ShowHitboxes())
	{
		const FColor Color = IsStrikeActive() ? FColor::Red : FColor::Silver;
		const float HalfArc = FMath::DegreesToRadians(AttackArcDegrees * 0.5f);
		DrawDebugCone(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 10.f), GetActorForwardVector(), AttackRange, HalfArc, 0.f, 24, Color);
	}
}

AActor* AGreyboxBoss::FindTarget() const
{
	AActor* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UCombatComponent* Other = *It != this ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (Other && !Other->IsDead())
		{
			const double DistSq = FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = *It;
			}
		}
	}
	return Best;
}

void AGreyboxBoss::StrikeTargetsInRange(double HitTime)
{
	const FGreyboxAttack* Attack = CurrentAttack();
	if (!Attack)
	{
		return;
	}
	const float CosHalfArc = FMath::Cos(FMath::DegreesToRadians(AttackArcDegrees * 0.5f));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UCombatComponent* Other = *It != this ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (!Other || HitThisSwing.Contains(*It))
		{
			continue;
		}
		const FVector ToTarget = It->GetActorLocation() - GetActorLocation();
		if (ToTarget.SizeSquared2D() > FMath::Square(AttackRange) ||
			FVector::DotProduct(GetActorForwardVector(), ToTarget.GetSafeNormal2D()) < CosHalfArc)
		{
			continue;
		}
		HitThisSwing.Add(*It);
		FAttackData Hit = Attack->Hit;
		Hit.AttackId = Attack->Id;
		Hit.Instigator = this;
		Hit.HitTime = HitTime;
		const FHitResolution Resolution = Other->ResolveIncomingHit(Hit);
		if (Resolution.Outcome == EHitOutcome::PerfectDeflect && NextStrike == Attack->StrikeTimes.Num())
		{
			// A perfect deflect of the closing strike knocks the boss off balance for a moment.
			ExtraRecovery = DeflectStaggerTime;
		}
	}
}

void AGreyboxBoss::TrackTarget(float DeltaTime)
{
	float Rate = 0.f; // active frames never turn (section 9.3)
	if (Phase == EGreyboxPhase::Idle)
	{
		Rate = TrackingRate;
	}
	else if (Phase == EGreyboxPhase::Recovery)
	{
		Rate = RecoveryTrackingRate;
	}
	else if (!IsStrikeActive())
	{
		// Free turning only in the first wind-up; it slows before the strike and stays slow inside a series.
		Rate = (NextStrike == 0 && GetTimeToImpact() > TrackingLockTime) ? TrackingRate : LateTrackingRate;
	}

	const AActor* Target = FindTarget();
	if (!Target || Rate <= 0.f)
	{
		return;
	}
	const FRotator Wanted(0.f, (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Wanted, DeltaTime, Rate));
}

void AGreyboxBoss::UpdatePose()
{
	FRotator Pose = FRotator::ZeroRotator;
	const FGreyboxAttack* Attack = CurrentAttack();
	if (BodyMaterial)
	{
		const bool bStruck = bJoltFlash && JoltTime < JoltFlashSeconds;
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Combat->IsDead() ? DeadColor : bStruck ? StruckColor : Combat->IsPostureBroken() ? OpenColor : BodyColor);
	}
	// Ease-out: thrown back at once, then settles.
	TiltPivot->SetRelativeLocation(JoltOffset * FMath::Square(1.f - FMath::Min(JoltTime / JoltSeconds, 1.f)));
	if (Combat->IsDead())
	{
		Pose.Roll = DeadRoll;
	}
	else if (Combat->IsPostureBroken())
	{
		Pose.Roll = BrokenRoll;
	}
	else if (Attack && Phase == EGreyboxPhase::Recovery)
	{
		const FRotator LastStrike = SidedPose(*Attack, Attack->StrikePose, Attack->StrikeTimes.Num() - 1);
		Pose = FMath::Lerp(LastStrike, FRotator::ZeroRotator, RecoveryDuration() > 0.f ? PhaseTime / RecoveryDuration() : 1.f);
	}
	else if (Attack && Phase == EGreyboxPhase::Attacking)
	{
		if (IsStrikeActive())
		{
			// The strike itself is instant: no in-between frames to misread.
			Pose = SidedPose(*Attack, Attack->StrikePose, NextStrike - 1);
		}
		else if (Attack->StrikeTimes.IsValidIndex(NextStrike))
		{
			const bool bFirst = NextStrike == 0;
			const FRotator From = bFirst ? FRotator::ZeroRotator : SidedPose(*Attack, Attack->StrikePose, NextStrike - 1);
			const float FromTime = bFirst ? 0.f : Attack->StrikeTimes[NextStrike - 1] + ActiveTime;
			const float Span = Attack->StrikeTimes[NextStrike] - FromTime;
			const float Alpha = Span > 0.f ? FMath::Clamp((PhaseTime - FromTime) / Span, 0.f, 1.f) : 1.f;
			// Ease-out: most of the lean happens early, so the pose is readable long before the strike.
			Pose = FMath::Lerp(From, SidedPose(*Attack, Attack->WindUpPose, NextStrike), FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f));
		}
	}
	TiltPivot->SetRelativeRotation(Pose);
}
