#include "Game/DuelBossCharacter.h"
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

	SpawnTransform = GetActorTransform();
	Combat->OnReset.AddWeakLambda(this, [this]() { SetActorTransform(SpawnTransform); });
	Combat->OnDied.AddWeakLambda(this, [this]()
	{
		if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
		{
			GameMode->NotifyFightOver();
		}
	});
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

void ADuelBossCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const AActor* Target = FindTarget();
	if (!Target || Combat->IsDead() || Combat->IsPostureBroken())
	{
		return;
	}
	// Inside an action its tracking windows decide how fast the boss may turn (section 9.3):
	// zero on active frames. Outside of one it simply faces its opponent.
	const float Rate = Combat->IsActionActive() ? Combat->GetTrackingRate() : IdleTurnRate;
	TurnTowards(Target->GetActorLocation() - GetActorLocation(), Rate, DeltaTime);
}
