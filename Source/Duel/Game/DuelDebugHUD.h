#pragma once

#include "CoreMinimal.h"
#include "Game/DuelHUD.h"
#include "DuelDebugHUD.generated.h"

/**
 * The game HUD plus the debug overlay behind combat.ShowWindows: vitals as numbers and the
 * timeline of recent exchanges (press time against contact time, in ms).
 */
UCLASS()
class DUEL_API ADuelDebugHUD : public ADuelHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
