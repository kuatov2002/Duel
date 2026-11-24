#include "Combat/ActionData.h"
#include "Animation/AnimMontage.h"
#include "Combat/CombatNotifies.h"

void UActionData::GetHitWindows(TArray<FVector2f>& OutWindows) const
{
	OutWindows.Reset();
	for (const FAnimNotifyEvent& Event : Montage ? Montage->Notifies : TArray<FAnimNotifyEvent>())
	{
		if (Cast<UANS_HitWindow>(Event.NotifyStateClass))
		{
			OutWindows.Emplace((Event.GetTriggerTime() - MontageStartTime) / PlayRate, (Event.GetEndTriggerTime() - MontageStartTime) / PlayRate);
		}
	}
	OutWindows.Sort([](const FVector2f& A, const FVector2f& B) { return A.X < B.X; });
}
