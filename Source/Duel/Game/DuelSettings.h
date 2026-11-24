#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DuelSettings.generated.h"

class UCombatantData;
class UDuelInputConfig;
class UMaterialInterface;

/**
 * Project-level pointers to the data assets the C++ classes use. Stored in DefaultGame.ini so
 * swapping an asset is a text diff and needs no Blueprint subclass (Docs/DECISIONS.md, D3).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Duel"))
class DUEL_API UDuelSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UDuelSettings& Get() { return *GetDefault<UDuelSettings>(); }

	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UCombatantData> PlayerData;

	/** The greybox cube. Kept for the tests and bot runs that were built against it. */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UCombatantData> BossData;

	/** The humanoid boss with the two-handed sword. */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UCombatantData> SwordBossData;

	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UDuelInputConfig> InputConfig;

	/** Unlit material with a "Color" vector parameter, used by the outcome flash. */
	UPROPERTY(Config, EditAnywhere, Category = "Data")
	TSoftObjectPtr<UMaterialInterface> FlashMaterial;
};
