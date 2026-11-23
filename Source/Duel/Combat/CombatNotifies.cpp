#include "Combat/CombatNotifies.h"
#include "Combat/CombatComponent.h"
#include "Combat/DuelGameplayTags.h"
#include "Combat/WeaponTraceComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	UCombatComponent* FindCombat(const USkeletalMeshComponent* MeshComp)
	{
		// Null in the animation editor preview, where the mesh has no fighter behind it.
		const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
		return Owner ? Owner->FindComponentByClass<UCombatComponent>() : nullptr;
	}
}

void UANS_CombatWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UCombatComponent* Combat = FindCombat(MeshComp))
	{
		Combat->OpenWindow(GetWindowTag());
	}
}

void UANS_CombatWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (UCombatComponent* Combat = FindCombat(MeshComp))
	{
		Combat->CloseWindow(GetWindowTag());
	}
}

FString UANS_CombatWindow::GetNotifyName_Implementation() const
{
	const FGameplayTag Tag = GetWindowTag();
	return Tag.IsValid() ? Tag.ToString() : Super::GetNotifyName_Implementation();
}

FGameplayTag UANS_BufferOpen::GetWindowTag() const { return DuelTags::Window_BufferOpen; }
FGameplayTag UANS_ComboWindow::GetWindowTag() const { return DuelTags::Window_Combo; }
FGameplayTag UANS_IFrames::GetWindowTag() const { return DuelTags::State_Invulnerable; }
FGameplayTag UANS_SuperArmor::GetWindowTag() const { return DuelTags::State_SuperArmor; }
FGameplayTag UANS_DeflectWindow::GetWindowTag() const { return DuelTags::Window_Deflect; }

void UANS_Tracking::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UCombatComponent* Combat = FindCombat(MeshComp))
	{
		Combat->SetTrackingRate(Rate);
	}
}

void UANS_Tracking::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (UCombatComponent* Combat = FindCombat(MeshComp))
	{
		// Between tracking windows the fighter does not turn at all.
		Combat->SetTrackingRate(0.f);
	}
}

void UANS_HitWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	UWeaponTraceComponent* Trace = Owner ? Owner->FindComponentByClass<UWeaponTraceComponent>() : nullptr;
	const FAnimNotifyEvent* Event = EventReference.GetNotify();
	if (Trace && Event)
	{
		// The trace works from montage positions, not from this callback's frame: the notify
		// fires on whichever frame crosses the start, the exact start time is in the event.
		Trace->BeginWindow(Cast<UAnimMontage>(Animation), Event->GetTriggerTime(), Event->GetEndTriggerTime());
	}
}
