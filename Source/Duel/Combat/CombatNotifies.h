#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "CombatNotifies.generated.h"

/**
 * Every timing window of an action is one of these on its montage. They are markup only: the
 * animator drags them in the timeline, and UCombatComponent reads their time ranges when the
 * action starts and opens them from the montage position (UCombatComponent::RefreshWindows).
 *
 * They deliberately do nothing in NotifyBegin/NotifyEnd. The engine delivers queued notifies a
 * frame or two after the montage crossed them, which at 30 fps is a 30 to 60 ms error on a
 * 130 ms window, and a different error at every frame rate.
 */
UCLASS(Abstract)
class DUEL_API UANS_CombatWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	/** Tag held on the fighter while the window is open. */
	virtual FGameplayTag GetWindowTag() const PURE_VIRTUAL(UANS_CombatWindow::GetWindowTag, return FGameplayTag(););
	virtual FString GetNotifyName_Implementation() const override;
};

/** Presses that cannot act yet are queued while this is open. */
UCLASS(meta = (DisplayName = "Buffer Open"))
class DUEL_API UANS_BufferOpen : public UANS_CombatWindow
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetWindowTag() const override;
};

/** An attack press, live or queued, chains into the next attack while this is open. */
UCLASS(meta = (DisplayName = "Combo Window"))
class DUEL_API UANS_ComboWindow : public UANS_CombatWindow
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetWindowTag() const override;
};

/** The chosen kind of action may interrupt the current one at once while this is open. */
UCLASS(meta = (DisplayName = "Cancel Window"))
class DUEL_API UANS_CancelWindow : public UANS_CombatWindow
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (Categories = "Window.Cancel"))
	FGameplayTag CancelInto;

	virtual FGameplayTag GetWindowTag() const override { return CancelInto; }
};

/** Hits are avoided while this is open. */
UCLASS(meta = (DisplayName = "I-Frames"))
class DUEL_API UANS_IFrames : public UANS_CombatWindow
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetWindowTag() const override;
};

/** Light hits do not interrupt the action while this is open. */
UCLASS(meta = (DisplayName = "Super Armor"))
class DUEL_API UANS_SuperArmor : public UANS_CombatWindow
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetWindowTag() const override;
};

/**
 * Marks the guard stance's deflect frames for the animator and the debug view. The outcome of
 * a hit is NOT read from this window: it comes from the press timestamp (see ResolveIncomingHit).
 */
UCLASS(meta = (DisplayName = "Deflect Window"))
class DUEL_API UANS_DeflectWindow : public UANS_CombatWindow
{
	GENERATED_BODY()
public:
	virtual FGameplayTag GetWindowTag() const override;
};

/** How fast the fighter may turn towards its target during this part of the action. */
UCLASS(meta = (DisplayName = "Tracking"))
class DUEL_API UANS_Tracking : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	/** Degrees per second. 0 on active frames. */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = 0))
	float Rate = 360.f;
};

/** The weapon can hit while this is open. Read by UWeaponTraceComponent, which works from montage positions. */
UCLASS(meta = (DisplayName = "Hit Window"))
class DUEL_API UANS_HitWindow : public UAnimNotifyState
{
	GENERATED_BODY()
};

/**
 * Changes the play rate of the montage it sits on. This is how a clip is retimed to the design:
 * one rate up to the strike, another for the recovery, without touching the animation itself.
 * Applied by UCombatComponent::RefreshWindows, so it does not show in the animation editor preview.
 */
UCLASS(meta = (DisplayName = "Set Montage Play Rate"))
class DUEL_API UAN_SetMontagePlayRate : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = 0.05))
	float Rate = 1.f;

	virtual FString GetNotifyName_Implementation() const override;
};
