#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "DuelHitCameraShake.generated.h"

/** One short Perlin shake for every combat outcome; outcomes differ only by the scale they pass. */
UCLASS()
class DUEL_API UDuelHitCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UDuelHitCameraShake(const FObjectInitializer& ObjectInitializer);
};
