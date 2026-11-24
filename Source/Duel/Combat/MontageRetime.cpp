#include "Combat/MontageRetime.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"

void UMontageRetime::SetPieces(UAnimMontage* Montage, UAnimSequence* Clip, const TArray<FVector2D>& Knots, bool bAppend)
{
#if WITH_EDITOR
	if (!Montage || !Clip || Knots.Num() < 2 || Montage->SlotAnimTracks.Num() == 0)
	{
		return;
	}
	Montage->Modify();
	TArray<FAnimSegment>& Segments = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments;
	if (!bAppend)
	{
		Segments.Reset();
	}
	for (int32 Index = 1; Index < Knots.Num(); ++Index)
	{
		const FVector2D& From = Knots[Index - 1];
		const FVector2D& To = Knots[Index];
		if (To.X <= From.X || To.Y <= From.Y)
		{
			continue;
		}
		FAnimSegment& Segment = Segments.AddDefaulted_GetRef();
		Segment.SetAnimReference(Clip);
		Segment.StartPos = From.X;
		Segment.AnimStartTime = From.Y;
		Segment.AnimEndTime = To.Y;
		Segment.AnimPlayRate = (To.Y - From.Y) / (To.X - From.X);
		Segment.LoopingCount = 1;
		Segment.UpdateCachedPlayLength();
	}
	Montage->SetCompositeLength(Knots.Last().X);
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
#endif
}
