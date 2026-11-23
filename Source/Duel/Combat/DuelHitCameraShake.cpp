#include "Combat/DuelHitCameraShake.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

UDuelHitCameraShake::UDuelHitCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UPerlinNoiseCameraShakePattern>(TEXT("RootShakePattern")))
{
	UPerlinNoiseCameraShakePattern* Pattern = CastChecked<UPerlinNoiseCameraShakePattern>(GetRootShakePattern());
	Pattern->Duration = 0.18f;
	Pattern->BlendInTime = 0.f;
	Pattern->BlendOutTime = 0.12f;

	// Mostly rotation: it reads as an impact without moving the fighters on screen.
	Pattern->LocationAmplitudeMultiplier = 4.f;
	Pattern->LocationFrequencyMultiplier = 30.f;
	Pattern->Y.Amplitude = 1.f;
	Pattern->Y.Frequency = 1.f;
	Pattern->Z.Amplitude = 1.f;
	Pattern->Z.Frequency = 1.f;

	Pattern->RotationAmplitudeMultiplier = 0.8f;
	Pattern->RotationFrequencyMultiplier = 30.f;
	Pattern->Pitch.Amplitude = 1.f;
	Pattern->Pitch.Frequency = 1.f;
	Pattern->Yaw.Amplitude = 0.6f;
	Pattern->Yaw.Frequency = 1.f;
}
