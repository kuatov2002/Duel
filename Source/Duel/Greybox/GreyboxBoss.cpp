#include "Greybox/GreyboxBoss.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Game/DuelSettings.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float WindUpPitch = 25.f;   // leaning back
	constexpr float StrikePitch = -40.f;  // snapped forward
	constexpr float BrokenRoll = 80.f;    // toppled sideways while posture is broken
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

	Combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));

	Attack.AttackId = TEXT("Greybox");
	Attack.Damage = 20.f;
}

void AGreyboxBoss::BeginPlay()
{
	if (!Combat->Data)
	{
		Combat->Data = UDuelSettings::Get().BossData.LoadSynchronous();
	}
	Super::BeginPlay();

	Mesh->CreateAndSetMaterialInstanceDynamic(0)->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.2f, 0.15f));

	SpawnTransform = GetActorTransform();
	Attack.Instigator = this;
	Combat->OnReset.AddUObject(this, &AGreyboxBoss::HandleCombatReset);
}

void AGreyboxBoss::HandleCombatReset()
{
	SetActorTransform(SpawnTransform);
	EnterPhase(EGreyboxPhase::Idle);
	PhaseTime = 0.f;
	UpdatePose();
}

float AGreyboxBoss::PhaseDuration(EGreyboxPhase InPhase) const
{
	switch (InPhase)
	{
	case EGreyboxPhase::Idle: return IdleTime;
	case EGreyboxPhase::Telegraph: return TelegraphTime;
	case EGreyboxPhase::Active: return ActiveTime;
	default: return RecoveryTime;
	}
}

float AGreyboxBoss::GetTimeToImpact() const
{
	return Phase == EGreyboxPhase::Telegraph ? TelegraphTime - PhaseTime : -1.f;
}

void AGreyboxBoss::EnterPhase(EGreyboxPhase NewPhase)
{
	Phase = NewPhase;

	// Posture does not regenerate during the boss's own attacks (section 3).
	if (NewPhase == EGreyboxPhase::Idle)
	{
		Combat->StateTags.RemoveTag(DuelTags::State_Attacking);
	}
	else
	{
		Combat->StateTags.AddTag(DuelTags::State_Attacking);
	}

	if (NewPhase == EGreyboxPhase::Active)
	{
		HitThisSwing.Reset();
	}
}

void AGreyboxBoss::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (Combat->IsPostureBroken() || Combat->IsDead())
	{
		// The loop restarts from idle once the cube gets back up.
		EnterPhase(EGreyboxPhase::Idle);
		PhaseTime = 0.f;
		UpdatePose();
		return;
	}

	// DeltaTime is already scaled by this actor's CustomTimeDilation, so hitstop freezes the swing.
	PhaseTime += DeltaTime;
	while (PhaseTime >= PhaseDuration(Phase))
	{
		PhaseTime -= PhaseDuration(Phase);
		EnterPhase(static_cast<EGreyboxPhase>((static_cast<uint8>(Phase) + 1) % 4));

		if (Phase == EGreyboxPhase::Active)
		{
			// The window opened PhaseTime seconds before the end of this frame. Reporting that
			// moment instead of "now" keeps outcomes identical at 30, 60 and 144 fps.
			StrikeTargetsInRange(GetWorld()->GetTimeSeconds() - PhaseTime);
		}
	}

	if (Phase == EGreyboxPhase::Active)
	{
		// Someone who walks into the strike after it opened is hit at the current time.
		StrikeTargetsInRange(GetWorld()->GetTimeSeconds());
	}

	TrackTarget(DeltaTime);
	UpdatePose();

	if (DuelDebug::ShowHitboxes())
	{
		const FColor Color = Phase == EGreyboxPhase::Active ? FColor::Red : FColor::Silver;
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
		FAttackData Hit = Attack;
		Hit.HitTime = HitTime;
		Other->ResolveIncomingHit(Hit);
	}
}

void AGreyboxBoss::TrackTarget(float DeltaTime)
{
	float Rate = 0.f; // active frames never turn (section 9.3)
	switch (Phase)
	{
	case EGreyboxPhase::Idle: Rate = TrackingRate; break;
	case EGreyboxPhase::Telegraph: Rate = (TelegraphTime - PhaseTime > TrackingLockTime) ? TrackingRate : LateTrackingRate; break;
	case EGreyboxPhase::Recovery: Rate = RecoveryTrackingRate; break;
	default: break;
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
	if (Combat->IsPostureBroken())
	{
		Pose.Roll = BrokenRoll;
	}
	else
	{
		const float Alpha = PhaseDuration(Phase) > 0.f ? PhaseTime / PhaseDuration(Phase) : 1.f;
		switch (Phase)
		{
		// Ease-out: most of the lean happens early, so the pose is readable long before the strike.
		case EGreyboxPhase::Telegraph: Pose.Pitch = WindUpPitch * FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f); break;
		// The strike itself is instant: no in-between frames to misread.
		case EGreyboxPhase::Active: Pose.Pitch = StrikePitch; break;
		case EGreyboxPhase::Recovery: Pose.Pitch = FMath::Lerp(StrikePitch, 0.f, Alpha); break;
		default: break;
		}
	}
	TiltPivot->SetRelativeRotation(Pose);
}
