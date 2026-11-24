#include "Combat/OutcomeFlash.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"

namespace
{
	// Long enough to survive the hitstop it accompanies, short enough not to hide the next wind-up.
	constexpr float FlashLifetime = 0.22f;
}

AOutcomeFlash::AOutcomeFlash()
{
	PrimaryActorTick.bCanEverTick = true;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetCastShadows(false);
	RootComponent = Light;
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

	Flash->Light->SetLightColor(Color);
	Flash->Light->SetAttenuationRadius(Radius * 12.f);
	Flash->Tick(0.f);
}

void AOutcomeFlash::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Age += DeltaTime;
	// Full at once and fading: the first frame is the readable one.
	const float Remaining = FMath::Clamp(1.f - Age / FlashLifetime, 0.f, 1.f);
	Light->SetIntensity(Radius * 400.f * Remaining);
}
