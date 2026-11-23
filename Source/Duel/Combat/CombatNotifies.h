#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "CombatNotifies.generated.h"

/**
 * Every timing window of an action is one of these on its montage. They are deliberately
 * thin: each one only tells the combat component "this window is open / closed". All rules
 * live in UCombatComponent, so a window can be dragged in the montage timeline with no code change.
 */
UCLASS(Abstract)
class DUEL_API UANS_CombatWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

protected:
	/** Tag held on the fighter while the window is open. */
	virtual FGameplayTag GetWindowTag() const PURE_VIRTUAL(UANS_CombatWindow::GetWindowTag, return FGameplayTag(););
};

/** Presses that cannot act yet are queued while this is open. */
UCLASS(meta = (DisplayName = "Buffer Open"))
class DUEL_API UANS_BufferOpen : public UANS_CombatWindow
{
	GENERATED_BODY()
protected:
	virtual FGameplayTag GetWindowTag() const override;
};

/** An attack press, live or queued, chains into the next attack while this is open. */
UCLASS(meta = (DisplayName = "Combo Window"))
class DUEL_API UANS_ComboWindow : public UANS_CombatWindow
{
	GENERATED_BODY()
protected:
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
protected:
	virtual FGameplayTag GetWindowTag() const override { return CancelInto; }
};

/** Hits are avoided while this is open. */
UCLASS(meta = (DisplayName = "I-Frames"))
class DUEL_API UANS_IFrames : public UANS_CombatWindow
{
	GENERATED_BODY()
protected:
	virtual FGameplayTag GetWindowTag() const override;
};

/** Light hits do not interrupt the action while this is open. */
UCLASS(meta = (DisplayName = "Super Armor"))
class DUEL_API UANS_SuperArmor : public UANS_CombatWindow
{
	GENERATED_BODY()
protected:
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
protected:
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

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};

/** The weapon can hit while this is open. Hands its exact montage time range to the weapon trace. */
UCLASS(meta = (DisplayName = "Hit Window"))
class DUEL_API UANS_HitWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
};
