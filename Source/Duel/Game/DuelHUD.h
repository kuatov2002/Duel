#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DuelHUD.generated.h"

class UCombatComponent;

/**
 * The whole game HUD, drawn on the canvas: two posture bars and two health bars, no text and
 * no icons (REFERENCE_SPEC, D).
 *
 * A posture bar sits in the centre and grows both ways from its middle: the player's at the
 * bottom of the screen, the boss's at the top. It answers a blow in the frame of the blow; the
 * part just added is drawn lighter and takes 0.3 s to settle into the bar's colour, so a jump
 * is seen even out of the corner of the eye. From 85% up it blinks.
 */
UCLASS()
class DUEL_API ADuelHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	/** What one posture bar remembers between frames. */
	struct FPostureBar
	{
		/** Fraction the lighter trail has reached; it chases the real value. */
		float Trail = 0.f;
		/** Last fraction drawn, to report a change to FeelCapture once. */
		float Drawn = -1.f;
	};

	void DrawPostureBar(const UCombatComponent& Combat, FPostureBar& Bar, float CentreY, float WidthFraction, const TCHAR* Who);
	void DrawHealthBar(const UCombatComponent& Combat, float CentreY, float WidthFraction, int32 Pips);

	FPostureBar PlayerBar;
	FPostureBar BossBar;
};
