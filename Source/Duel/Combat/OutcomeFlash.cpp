#include "Combat/OutcomeFlash.h"
#include "Game/DuelSettings.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Long enough to survive the hitstop it accompanies, short enough not to hide the next wind-up.
	constexpr float FlashLifetime = 0.22f;
	constexpr float SphereMeshRadius = 50.f;
}

AOutcomeFlash::AOutcomeFlash()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	Ball->SetStaticMesh(Sphere.Object);
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetCastShadow(false);
	RootComponent = Ball;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetCastShadows(false);
}

void AOutcomeFlash::Spawn(UWorld* World, const FVector& Location, const FLinearColor& Color, float Radius)
{
	if (!World || Radius <= 0.f)
	{
		return;
	}
	AOutcomeFlash* Flash = World->SpawnActor<AOutcomeFlash>(Location, FRotator::ZeroRotator);
	if (!Flash)
	{
		return;
	}
	Flash->Radius = Radius;
	Flash->SetLifeSpan(FlashLifetime);

	if (UMaterialInterface* Material = UDuelSettings::Get().FlashMaterial.LoadSynchronous())
	{
		Flash->Ball->SetMaterial(0, Material);
		Flash->Ball->CreateAndSetMaterialInstanceDynamic(0)->SetVectorParameterValue(TEXT("Color"), Color);
	}
	Flash->Light->SetLightColor(Color);
	Flash->Light->SetAttenuationRadius(Radius * 12.f);
	Flash->Tick(0.f);
}

void AOutcomeFlash::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Age += DeltaTime;
	// Pops to full size at once and shrinks: the first frame is the readable one.
	const float Remaining = FMath::Clamp(1.f - Age / FlashLifetime, 0.f, 1.f);
	Ball->SetWorldScale3D(FVector(Radius / SphereMeshRadius * FMath::Lerp(0.3f, 1.f, Remaining)));
	Light->SetIntensity(Radius * 400.f * Remaining);
}
