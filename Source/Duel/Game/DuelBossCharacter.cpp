#include "Game/DuelBossCharacter.h"
#include "Animation/AnimInstance.h"
#include "Combat/ActionData.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ADuelBossCharacter::ADuelBossCharacter()
{
	// The boss turns by its own rules (tracking windows), never by a controller.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	// No controller possesses it, and root motion still has to move the capsule.
	GetCharacterMovement()->bRunPhysicsWithNoController = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Pauldron = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pauldron"));
	Pauldron->SetupAttachment(GetMesh(), TEXT("upperarm_l"));
	Pauldron->SetStaticMesh(Sphere.Object);
	Pauldron->SetRelativeScale3D(FVector(0.34f, 0.3f, 0.3f));
	Pauldron->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	SpawnTransform = GetActorTransform();
	Combat->OnReset.AddWeakLambda(this, [this]()
	{
		SetActorTransform(SpawnTransform);
		RestartPause();
	});
	Combat->OnLifeLost.AddUObject(this, &ADuelBossCharacter::RestartPause);
	Combat->OnHitResolved.AddUObject(this, &ADuelBossCharacter::HandleHitTaken);
	Combat->OnDied.AddWeakLambda(this, [this]()
	{
		if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
		{
			GameMode->NotifyFightOver();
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

void ADuelBossCharacter::RestartPause()
{
	PauseLeft = Random.FRandRange(IdleTimeMin, FMath::Max(IdleTimeMin, IdleTimeMax));
}

void ADuelBossCharacter::HandleHitTaken(const FHitResolution& Resolution)
{
	if (Resolution.bAutoDeflected)
	{
		// Turn taking (REFERENCE_SPEC, E): having deflected by rule, the boss answers at once.
		PauseLeft = CounterDelay;
		bCounterPending = true;
	}
}

const UActionData* ADuelBossCharacter::PickAttack()
{
	const TArray<TObjectPtr<UActionData>>& Attacks = Combat->GetData().AttackSet;
	const FName Forced = DuelDebug::BossAttackForce();
	TArray<int32> Candidates;
	for (int32 Index = 0; Index < Attacks.Num(); ++Index)
	{
		// Forced by the console for tuning one attack; otherwise anything but the one just used.
		if (Attacks[Index] && (Forced.IsNone() ? Index != LastAttackIndex || Attacks.Num() == 1 : Attacks[Index]->Hit.AttackId == Forced))
		{
			Candidates.Add(Index);
		}
	}
	if (Candidates.Num() == 0)
	{
		return nullptr;
	}
	LastAttackIndex = Candidates[Random.RandHelper(Candidates.Num())];
	return Attacks[LastAttackIndex];
}

void ADuelBossCharacter::StartAttack(const UActionData* Attack)
{
	// What a watching player knows of this attack: when each blow lands (the middle of its
	// damage window) and when it is over.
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
	Combat->HoldGuard(false);
	Combat->StartAction(Attack);
}

void ADuelBossCharacter::GetTelegraph(FBossTelegraph& Out) const
{
	Out = FBossTelegraph();
	Out.AttackSerial = AttackSerial;
	const UActionData* Action = Combat->GetCurrentAction();
	if (!Action)
	{
		return;
	}
	if (!Combat->GetData().AttackSet.Contains(Action))
	{
		// Thrown back or staggered: open.
		Out.bRecovering = true;
		return;
	}
	const UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	Out.Elapsed = Anim ? (Anim->Montage_GetPosition(Action->Montage) - Action->MontageStartTime) / Action->PlayRate : 0.f;
	Out.StrikeTimes = StrikeTimes;
	while (Out.NextStrike < StrikeEnds.Num() && Out.Elapsed > StrikeEnds[Out.NextStrike])
	{
		++Out.NextStrike;
	}
	Out.bRecovering = Out.NextStrike == StrikeEnds.Num();
}

void ADuelBossCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const AActor* Target = FindTarget();
	if (!Target || Combat->IsDead() || Combat->IsPostureBroken())
	{
		bWasActing = true; // getting up counts as the end of an action: a fresh pause follows
		return;
	}
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();

	if (Combat->IsActionActive())
	{
		// Inside an action its tracking windows decide how fast the boss may turn (section 9.3):
		// zero on active frames.
		bWasActing = true;
		TurnTowards(ToTarget, Combat->GetTrackingRate(), DeltaTime);
		return;
	}
	if (bWasActing)
	{
		bWasActing = false;
		if (!bCounterPending)
		{
			RestartPause();
		}
	}

	// Between attacks the boss guards and faces its opponent. Its body is open only while it
	// attacks (trading through super armor) and while it recovers.
	if (!Combat->IsGuardHeld())
	{
		Combat->HoldGuard(true);
	}
	TurnTowards(ToTarget, IdleTurnRate, DeltaTime);

	// Punish (section 9.4): the moment the opponent's guard breaks, stop waiting.
	const UCombatComponent* TargetCombat = Target->FindComponentByClass<UCombatComponent>();
	const bool bTargetBroken = TargetCombat && TargetCombat->IsPostureBroken();
	if (bTargetBroken && !bTargetWasBroken)
	{
		PauseLeft = FMath::Min(PauseLeft, CounterDelay);
	}
	bTargetWasBroken = bTargetBroken;

	// DeltaTime is on this actor's clock, so hitstop holds the pause too.
	PauseLeft -= DeltaTime;
	if (ToTarget.Size2D() > AttackDistance)
	{
		AddMovementInput(ToTarget.GetSafeNormal2D());
	}
	else if (PauseLeft <= 0.f && (!bPassive || bCounterPending))
	{
		if (const UActionData* Attack = PickAttack())
		{
			StartAttack(Attack);
		}
	}
}
