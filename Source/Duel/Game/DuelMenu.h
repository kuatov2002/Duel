#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DuelMenu.generated.h"

class UCanvas;

/**
 * The pause menu and the settings, drawn on the canvas by ADuelHUD and driven by
 * ADuelPlayerController::InputKey (it is read while the game is paused, when actions are not).
 * Text appears only here: the fight itself shows bars and nothing else, and the controls are
 * listed only on the settings page (CombatDesign 11-12).
 *
 * Settings are kept in GameUserSettings.ini, section [Duel.Settings].
 */
struct DUEL_API FDuelMenu
{
	enum class EPage : uint8 { Closed, Main, Settings, Controls };

	EPage Page = EPage::Closed;
	int32 Selected = 0;

	// Settings.
	float Volume = 0.8f;
	float LookSensitivity = 1.f;
	bool bInvertY = false;
	float ShakeScale = 1.f;

	static FDuelMenu& Get();

	bool IsOpen() const { return Page != EPage::Closed; }
	/** Returns true if the key was the menu's to handle. */
	bool HandleKey(APlayerController* Controller, const FKey& Key);
	void Draw(UCanvas* Canvas, APlayerController* Controller) const;

	void Load();
	void Save() const;
	/** Pushes the settings into the engine: volume, camera shake. Look settings are read by the pawn. */
	void Apply() const;

private:
	void Open(APlayerController* Controller, EPage NewPage);
	void Close(APlayerController* Controller);
	int32 NumItems() const;
	void Activate(APlayerController* Controller);
	void Adjust(int32 Direction);
};

/** The human player's controller: opens the pause menu and feeds it keys while the game is paused. */
UCLASS()
class DUEL_API ADuelPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
};
