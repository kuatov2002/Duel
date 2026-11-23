#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DuelDebugHUD.generated.h"

/**
 * Debug overlay behind combat.ShowWindows: vitals as numbers and the timeline of recent
 * exchanges (press time against contact time, in ms). Not the game HUD.
 */
UCLASS()
class DUEL_API ADuelDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
