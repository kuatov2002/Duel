#include "Combat/CombatantData.h"

UCombatantData::UCombatantData()
{
	// Section 8 table. Sounds are assigned in the assets.
	auto Add = [this](EHitOutcome Outcome, float Hitstop, float Shake)
	{
		FOutcomeFeedback& Entry = Feedback.Add(Outcome);
		Entry.Hitstop = Hitstop;
		Entry.ShakeScale = Shake;
	};
	Add(EHitOutcome::PerfectDeflect, 0.07f, 0.6f);
	Add(EHitOutcome::LateDeflect, 0.04f, 0.25f);
	Add(EHitOutcome::Guard, 0.03f, 0.f);
	Add(EHitOutcome::Hit, 0.08f, 1.0f);

	PostureBreakFeedback.Hitstop = 0.12f;
	PostureBreakFeedback.ShakeScale = 1.5f;
}
