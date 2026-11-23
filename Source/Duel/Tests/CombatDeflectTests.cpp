#include "Tests/CombatTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "GameFramework/WorldSettings.h"
#include "Greybox/GreyboxBoss.h"

namespace
{
	constexpr EAutomationTestFlags DuelTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Defender at the origin facing +X, attacker in front of it. */
	struct FDuelPair
	{
		FCombatTestWorld World;
		UCombatComponent* Defender;
		UCombatComponent* Attacker;

		FDuelPair()
		{
			Defender = World.SpawnFighter(FVector::ZeroVector, 0.f);
			Attacker = World.SpawnFighter(FVector(200.f, 0.f, 0.f), 180.f);
			// Start away from time zero so a test can place a hit before a press.
			World.Advance(1.f);
		}

		FAttackData MakeAttack(double SecondsFromNow = 0.0) const
		{
			FAttackData Attack;
			Attack.AttackId = TEXT("Test");
			Attack.Damage = 20.f;
			Attack.Instigator = Attacker->GetOwner();
			Attack.HitTime = World.Now() + SecondsFromNow;
			return Attack;
		}

		/** Fresh state, one press, then a hit that lands Delay seconds after the press. */
		FHitResolution PressThenHit(double Delay, bool bHold, FAttackData Attack)
		{
			Defender->ResetCombatState();
			Attacker->ResetCombatState();
			Defender->PressGuard();
			if (!bHold)
			{
				Defender->ReleaseGuard();
			}
			Attack.HitTime = World.Now() + Delay;
			return Defender->ResolveIncomingHit(Attack);
		}

		FHitResolution PressThenHit(double Delay, bool bHold = true)
		{
			return PressThenHit(Delay, bHold, MakeAttack());
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeflectWindowsTest, "Duel.Combat.Deflect.Windows", DuelTestFlags)
bool FDeflectWindowsTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;

	// The window opens on the press itself: zero startup.
	TestOutcome(*this, TEXT("hit on the frame of the press"), Pair.PressThenHit(0.0).Outcome, EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("149 ms after press"), Pair.PressThenHit(0.149).Outcome, EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("151 ms after press"), Pair.PressThenHit(0.151).Outcome, EHitOutcome::LateDeflect);
	TestOutcome(*this, TEXT("229 ms after press"), Pair.PressThenHit(0.229).Outcome, EHitOutcome::LateDeflect);
	TestOutcome(*this, TEXT("231 ms after press, still holding"), Pair.PressThenHit(0.231, true).Outcome, EHitOutcome::Guard);
	TestOutcome(*this, TEXT("231 ms after press, released"), Pair.PressThenHit(0.231, false).Outcome, EHitOutcome::Hit);
	TestOutcome(*this, TEXT("tap still deflects after release"), Pair.PressThenHit(0.1, false).Outcome, EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("press 10 ms after contact"), Pair.PressThenHit(-0.010).Outcome, EHitOutcome::Hit);

	Pair.Defender->ResetCombatState();
	const FHitResolution NoPress = Pair.Defender->ResolveIncomingHit(Pair.MakeAttack());
	TestOutcome(*this, TEXT("no press"), NoPress.Outcome, EHitOutcome::Hit);
	TestFalse(TEXT("no press is reported as no press"), NoPress.bHadPress);

	const FHitResolution Early = Pair.PressThenHit(0.037);
	TestEqual(TEXT("offset is press minus hit, in ms"), Early.PressOffsetMs, -37.f, 0.01f);

	// Outcomes by the numbers of sections 3 and 4.
	Pair.PressThenHit(0.05);
	TestEqual(TEXT("perfect: no damage"), Pair.Defender->GetHealth(), 100.f);
	TestEqual(TEXT("perfect: defender posture"), Pair.Defender->GetPosture(), 3.f);
	TestEqual(TEXT("perfect: attacker posture"), Pair.Attacker->GetPosture(), 8.f);

	Pair.PressThenHit(0.2);
	TestEqual(TEXT("late: no damage"), Pair.Defender->GetHealth(), 100.f);
	TestEqual(TEXT("late: defender posture"), Pair.Defender->GetPosture(), 8.f);
	TestEqual(TEXT("late: attacker posture"), Pair.Attacker->GetPosture(), 4.f);

	Pair.PressThenHit(0.3);
	TestEqual(TEXT("guard: no damage"), Pair.Defender->GetHealth(), 100.f);
	TestEqual(TEXT("guard: defender posture"), Pair.Defender->GetPosture(), 12.f);
	TestEqual(TEXT("guard: attacker posture"), Pair.Attacker->GetPosture(), 0.f);

	FAttackData Heavy = Pair.MakeAttack();
	Heavy.bHeavy = true;
	Pair.PressThenHit(0.3, true, Heavy);
	TestEqual(TEXT("heavy guard: defender posture"), Pair.Defender->GetPosture(), 25.f);

	Pair.PressThenHit(-0.010);
	TestEqual(TEXT("hit: damage"), Pair.Defender->GetHealth(), 80.f);
	TestEqual(TEXT("hit: defender posture"), Pair.Defender->GetPosture(), 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeflectSpamTest, "Duel.Combat.Deflect.SpamPenalty", DuelTestFlags)
bool FDeflectSpamTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;
	UCombatComponent* Defender = Pair.Defender;

	// Three presses 100 ms apart: 150 -> 100 -> 50 ms.
	Defender->PressGuard();
	Pair.World.Advance(0.1f);
	TestEqual(TEXT("second press would get"), Defender->GetNextPerfectWindow(), 0.100f, 0.001f);
	Defender->PressGuard();
	Pair.World.Advance(0.1f);
	TestEqual(TEXT("third press would get"), Defender->GetNextPerfectWindow(), 0.050f, 0.001f);
	Defender->PressGuard();
	TestOutcome(*this, TEXT("60 ms after a penalised press"), Defender->ResolveIncomingHit(Pair.MakeAttack(0.06)).Outcome, EHitOutcome::LateDeflect);

	// The window never drops below the floor.
	Defender->ResetCombatState();
	for (int32 Press = 0; Press < 8; ++Press)
	{
		Defender->PressGuard();
		Pair.World.Advance(0.1f);
	}
	TestEqual(TEXT("floor"), Defender->GetNextPerfectWindow(), 0.050f, 0.001f);
	Defender->PressGuard();
	TestOutcome(*this, TEXT("40 ms after a floor press"), Defender->ResolveIncomingHit(Pair.MakeAttack(0.04)).Outcome, EHitOutcome::PerfectDeflect);

	// 500 ms of rest clears the penalty.
	Defender->ResetCombatState();
	Defender->PressGuard();
	Pair.World.Advance(0.1f);
	Defender->PressGuard();
	Pair.World.Advance(0.55f);
	TestEqual(TEXT("after rest"), Defender->GetNextPerfectWindow(), 0.150f, 0.001f);

	// A successful deflect clears it at once, so a fast series is answered by rhythm.
	Defender->ResetCombatState();
	Defender->PressGuard();
	Pair.World.Advance(0.1f);
	Defender->PressGuard();
	TestOutcome(*this, TEXT("second press of a series"), Defender->ResolveIncomingHit(Pair.MakeAttack(0.05)).Outcome, EHitOutcome::PerfectDeflect);
	Pair.World.Advance(0.2f);
	TestEqual(TEXT("after success"), Defender->GetNextPerfectWindow(), 0.150f, 0.001f);
	TestEqual(TEXT("spam count after success"), Defender->GetSpamCount(), 0);

	// One press answers one hit: the second hit of a series needs its own press.
	Defender->ResetCombatState();
	Defender->PressGuard();
	Defender->ResolveIncomingHit(Pair.MakeAttack(0.05));
	TestOutcome(*this, TEXT("second hit on the same held press"), Defender->ResolveIncomingHit(Pair.MakeAttack(0.10)).Outcome, EHitOutcome::Guard);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeflectArcTest, "Duel.Combat.Deflect.FrontalArc", DuelTestFlags)
bool FDeflectArcTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;
	auto HitFromAngle = [&Pair](float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		Pair.Attacker->GetOwner()->SetActorLocation(FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.f) * 200.f);
		return Pair.PressThenHit(0.05).Outcome;
	};

	// 140 degree sector: 70 to each side.
	TestOutcome(*this, TEXT("front"), HitFromAngle(0.f), EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("69 degrees"), HitFromAngle(69.f), EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("-69 degrees"), HitFromAngle(-69.f), EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("71 degrees"), HitFromAngle(71.f), EHitOutcome::Hit);
	TestOutcome(*this, TEXT("behind"), HitFromAngle(180.f), EHitOutcome::Hit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FResolveOrderTest, "Duel.Combat.Resolve.Order", DuelTestFlags)
bool FResolveOrderTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;

	FAttackData Sweep = Pair.MakeAttack();
	Sweep.PerilousType = EPerilousType::Sweep;
	TestOutcome(*this, TEXT("sweep ignores a perfect press"), Pair.PressThenHit(0.05, true, Sweep).Outcome, EHitOutcome::Hit);

	FAttackData Thrust = Pair.MakeAttack();
	Thrust.PerilousType = EPerilousType::Thrust;
	Thrust.bCanGuard = false;
	TestOutcome(*this, TEXT("thrust can be deflected"), Pair.PressThenHit(0.05, true, Thrust).Outcome, EHitOutcome::PerfectDeflect);
	TestOutcome(*this, TEXT("thrust goes through a held guard"), Pair.PressThenHit(0.3, true, Thrust).Outcome, EHitOutcome::Hit);

	FAttackData NoDeflect = Pair.MakeAttack();
	NoDeflect.bCanDeflect = false;
	TestOutcome(*this, TEXT("undeflectable hit is guarded"), Pair.PressThenHit(0.05, true, NoDeflect).Outcome, EHitOutcome::Guard);

	// I-frames come first, even over a perfect press.
	Pair.Defender->ResetCombatState();
	Pair.Defender->StateTags.AddTag(DuelTags::State_Invulnerable);
	Pair.Defender->PressGuard();
	TestOutcome(*this, TEXT("i-frames"), Pair.Defender->ResolveIncomingHit(Pair.MakeAttack(0.05)).Outcome, EHitOutcome::Avoided);
	TestEqual(TEXT("i-frames: no damage"), Pair.Defender->GetHealth(), 100.f);
	TestEqual(TEXT("i-frames: no posture"), Pair.Defender->GetPosture(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPostureTest, "Duel.Combat.Posture", DuelTestFlags)
bool FPostureTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;
	UCombatComponent* Defender = Pair.Defender;

	// A perfect deflect fills the bar but never breaks it.
	for (int32 Hit = 0; Hit < 40; ++Hit)
	{
		Defender->PressGuard();
		Defender->ResolveIncomingHit(Pair.MakeAttack(0.05));
	}
	TestEqual(TEXT("full bar after perfect deflects"), Defender->GetPosture(), 100.f);
	TestFalse(TEXT("not broken by perfect deflects"), Defender->IsPostureBroken());

	// A plain guard on a full bar does.
	int32 NumBreaks = 0;
	Defender->OnPostureBroken.AddLambda([&NumBreaks]() { ++NumBreaks; });
	Defender->PressGuard();
	const FHitResolution Break = Defender->ResolveIncomingHit(Pair.MakeAttack(0.3));
	TestOutcome(*this, TEXT("breaking hit"), Break.Outcome, EHitOutcome::Guard);
	TestTrue(TEXT("guard break reported"), Break.bPostureBroken);
	TestTrue(TEXT("broken"), Defender->IsPostureBroken());
	TestEqual(TEXT("break event"), NumBreaks, 1);
	TestFalse(TEXT("guard dropped"), Defender->IsGuardHeld());

	// Helpless for the stagger: cannot guard, and is hit.
	Defender->PressGuard();
	TestFalse(TEXT("cannot guard while broken"), Defender->IsGuardHeld());
	TestOutcome(*this, TEXT("hit while broken"), Defender->ResolveIncomingHit(Pair.MakeAttack()).Outcome, EHitOutcome::Hit);

	Pair.World.Advance(1.0f);
	TestTrue(TEXT("still broken at 1.0 s"), Defender->IsPostureBroken());
	Pair.World.Advance(0.3f);
	TestFalse(TEXT("recovered after 1.2 s"), Defender->IsPostureBroken());
	TestEqual(TEXT("posture reset to half"), Defender->GetPosture(), 50.f, 0.01f);

	// Regeneration: 1 s delay, then 15 per second.
	Defender->ResetCombatState();
	Defender->ResolveIncomingHit(Pair.MakeAttack());
	Defender->ResolveIncomingHit(Pair.MakeAttack());
	TestEqual(TEXT("two hits"), Defender->GetPosture(), 20.f);
	Pair.World.Advance(0.9f);
	TestEqual(TEXT("no regen during the delay"), Defender->GetPosture(), 20.f);
	Pair.World.Advance(0.6f);
	TestEqual(TEXT("regen after the delay"), Defender->GetPosture(), 20.f - 15.f * 0.5f, 0.6f);

	// Holding guard doubles it.
	Defender->ResetCombatState();
	Defender->ResolveIncomingHit(Pair.MakeAttack());
	Defender->ResolveIncomingHit(Pair.MakeAttack());
	Defender->PressGuard();
	Pair.World.Advance(1.5f);
	TestEqual(TEXT("regen while guarding"), Defender->GetPosture(), 20.f - 30.f * 0.5f, 1.2f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitstopTest, "Duel.Combat.Hitstop", DuelTestFlags)
bool FHitstopTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;
	UCombatComponent* Defender = Pair.Defender;

	Defender->PressGuard();
	Defender->ResolveIncomingHit(Pair.MakeAttack(0.05));
	TestTrue(TEXT("defender frozen"), Defender->GetOwner()->CustomTimeDilation < 0.1f);
	TestTrue(TEXT("attacker frozen"), Pair.Attacker->GetOwner()->CustomTimeDilation < 0.1f);
	TestEqual(TEXT("global dilation untouched"), Pair.World.World->GetWorldSettings()->GetEffectiveTimeDilation(), 1.f);

	const double TimeBefore = Pair.World.Now();
	Pair.World.Advance(0.05f);
	TestTrue(TEXT("still frozen at 50 ms"), Defender->IsInHitstop());

	// Input is not frozen with the actor.
	Defender->ReleaseGuard();
	Defender->PressGuard();
	TestTrue(TEXT("press accepted during hitstop"), Defender->IsGuardHeld());
	TestOutcome(*this, TEXT("press during hitstop deflects"), Defender->ResolveIncomingHit(Pair.MakeAttack(0.05)).Outcome, EHitOutcome::PerfectDeflect);

	// The second hit restarted the 70 ms hitstop.
	Pair.World.Advance(0.1f);
	TestFalse(TEXT("released"), Defender->IsInHitstop());
	TestEqual(TEXT("defender dilation restored"), Defender->GetOwner()->CustomTimeDilation, 1.f);
	TestEqual(TEXT("attacker dilation restored"), Pair.Attacker->GetOwner()->CustomTimeDilation, 1.f);
	TestEqual(TEXT("world time kept running"), Pair.World.Now() - TimeBefore, 0.15, 0.001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeathTest, "Duel.Combat.Death", DuelTestFlags)
bool FDeathTest::RunTest(const FString& Parameters)
{
	FDuelPair Pair;
	UCombatComponent* Defender = Pair.Defender;

	int32 NumDeaths = 0;
	int32 NumResolved = 0;
	Defender->OnDied.AddLambda([&NumDeaths]() { ++NumDeaths; });
	Defender->OnHitResolved.AddLambda([&NumResolved](const FHitResolution&) { ++NumResolved; });

	FHitResolution Last;
	for (int32 Hit = 0; Hit < 5; ++Hit)
	{
		Last = Defender->ResolveIncomingHit(Pair.MakeAttack());
		// Stay clear of the guard break so only health is under test.
		Pair.World.Advance(2.f);
	}
	TestTrue(TEXT("fifth 20-damage hit kills"), Last.bKilled);
	TestTrue(TEXT("dead"), Defender->IsDead());
	TestEqual(TEXT("death event fires once"), NumDeaths, 1);

	// Section 13.5: nothing happens to a corpse.
	TestOutcome(*this, TEXT("hit after death"), Defender->ResolveIncomingHit(Pair.MakeAttack()).Outcome, EHitOutcome::Avoided);
	TestEqual(TEXT("no further events"), NumResolved, 5);
	TestEqual(TEXT("no second death"), NumDeaths, 1);

	Defender->ResetCombatState();
	TestEqual(TEXT("reset restores health"), Defender->GetHealth(), 100.f);
	TestFalse(TEXT("reset clears death"), Defender->IsDead());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreyboxFrameRateTest, "Duel.Greybox.SameOutcomesAtAnyFrameRate", DuelTestFlags)
bool FGreyboxFrameRateTest::RunTest(const FString& Parameters)
{
	// The defender presses a fixed lead before each strike; the lead cycles through values
	// that should give Perfect, Late, Guard and (no press) Hit.
	const TArray<float> Leads = { 0.10f, 0.20f, 0.40f, -1.f };
	const TArray<EHitOutcome> Expected = { EHitOutcome::PerfectDeflect, EHitOutcome::LateDeflect, EHitOutcome::Guard, EHitOutcome::Hit };
	const int32 NumSwings = 8;

	for (const float Fps : { 30.f, 60.f, 144.f })
	{
		FCombatTestWorld World;
		AGreyboxBoss* Boss = World.World->SpawnActor<AGreyboxBoss>(FVector::ZeroVector, FRotator::ZeroRotator);
		UCombatComponent* Defender = World.SpawnFighter(FVector(200.f, 0.f, 0.f), 180.f);

		TArray<EHitOutcome> Outcomes;
		Defender->OnHitResolved.AddLambda([&Outcomes](const FHitResolution& Resolution) { Outcomes.Add(Resolution.Outcome); });

		bool bPressedThisSwing = false;
		const int32 MaxFrames = FMath::RoundToInt(40.f * Fps);
		for (int32 Frame = 0; Frame < MaxFrames && Outcomes.Num() < NumSwings; ++Frame)
		{
			World.Tick(1.f / Fps);

			const float TimeToImpact = Boss->GetTimeToImpact();
			if (TimeToImpact < 0.f)
			{
				if (Boss->GetPhase() == EGreyboxPhase::Recovery)
				{
					Defender->ReleaseGuard();
					bPressedThisSwing = false;
				}
				continue;
			}
			const float Lead = Leads[Outcomes.Num() % Leads.Num()];
			if (!bPressedThisSwing && Lead >= 0.f && TimeToImpact <= Lead)
			{
				Defender->PressGuard();
				bPressedThisSwing = true;
			}
		}

		// Exactly one hit per swing, and the same outcomes at every frame rate.
		if (TestEqual(FString::Printf(TEXT("%.0f fps: hits"), Fps), Outcomes.Num(), NumSwings))
		{
			for (int32 Swing = 0; Swing < NumSwings; ++Swing)
			{
				TestOutcome(*this, *FString::Printf(TEXT("%.0f fps: swing %d"), Fps, Swing), Outcomes[Swing], Expected[Swing % Expected.Num()]);
			}
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
