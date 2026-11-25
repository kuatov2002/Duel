#include "Combat/CombatantData.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Combat/ActionData.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequenceBase.h"

UCombatantData::UCombatantData()
{
	// Section 8 table. Sounds are assigned in the assets.
	auto Add = [this](EHitOutcome Outcome, float Hitstop, float Shake, const FLinearColor& FlashColor, float FlashSize)
	{
		FOutcomeFeedback& Entry = Feedback.Add(Outcome);
		Entry.Hitstop = Hitstop;
		Entry.ShakeScale = Shake;
		Entry.FlashColor = FlashColor;
		Entry.FlashSize = FlashSize;
	};
	// Best outcome = biggest and brightest; a plain guard is small and cold; a hit is red.
	Add(EHitOutcome::PerfectDeflect, 0.07f, 0.6f, FLinearColor(1.f, 0.8f, 0.2f), 90.f);
	Add(EHitOutcome::LateDeflect, 0.04f, 0.25f, FLinearColor(1.f, 0.4f, 0.05f), 50.f);
	Add(EHitOutcome::Guard, 0.03f, 0.f, FLinearColor(0.45f, 0.6f, 1.f), 28.f);
	Add(EHitOutcome::Hit, 0.08f, 1.0f, FLinearColor(1.f, 0.05f, 0.05f), 70.f);

	PostureBreakFeedback.Hitstop = 0.12f;
	PostureBreakFeedback.ShakeScale = 1.5f;
	PostureBreakFeedback.FlashColor = FLinearColor::White;
	PostureBreakFeedback.FlashSize = 130.f;

	// Section 8: the biggest moment gets the longest stop.
	DeathblowFeedback.Hitstop = 0.15f;
	DeathblowFeedback.ShakeScale = 2.f;
	DeathblowFeedback.FlashColor = FLinearColor::White;
	// Bigger than any other flash, but small enough that both fighters stay visible through it.
	DeathblowFeedback.FlashSize = 110.f;
}

UAnimSequenceBase* FDirectionalClips::Pick(float DirectionDegrees) const
{
	if (Clips.Num() == 0)
	{
		return nullptr;
	}
	// Nearest of N evenly spaced directions, clockwise from ahead.
	const float Step = 360.f / Clips.Num();
	const int32 Index = FMath::RoundToInt(FMath::Fmod(DirectionDegrees + 360.f, 360.f) / Step) % Clips.Num();
	return Clips[Index];
}
