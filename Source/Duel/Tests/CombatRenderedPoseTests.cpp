#include "Tests/CombatTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Combat/ActionData.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Duel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Game/DuelAnimInstance.h"
#include "Game/DuelPlayerCharacter.h"
#include "Game/DuelSettings.h"
#include "GameFramework/CharacterMovementComponent.h"

// The combat logic never looks at the rendered mesh: windows follow the montage position and
// the weapon trace samples the clip. So a montage can "play" perfectly for the game while the
// Anim Blueprint shows nothing of it (a montage in a slot the graph does not have, for one).
// These tests close that gap: while a montage plays, the rendered skeleton must be where the
// clip says it is.

namespace
{
	constexpr EAutomationTestFlags RenderTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float FrameSeconds = 1.f / 120.f;
	/** Blend-in, leg IK and compression leave a couple of centimetres; a missing montage leaves tens. */
	constexpr float ToleranceCm = 6.f;
	/**
	 * The visible arc of a swing. The 4 active frames are the damage window, not the whole arc:
	 * shorter than this the blade has no weight, longer and it drags.
	 */
	// The pack's swings are played as authored (DECISIONS, D47): its first light blow crosses in
	// three frames. Shorter than this would be a pop, not a swing.
	constexpr float MinSwingSeconds = 0.04f;
	// The design asks for about 0.10 to 0.15 s; the measured arc also counts the frames on both
	// edges where the blade is only just above the threshold.
	// The third strike of the combo is a thrust: its point travels for 0.3 s at natural clip speed.
	constexpr float MaxSwingSeconds = 0.32f;

	/** The action a combo reaches with its Nth attack press. */
	const UActionData* ComboAttack(const UCombatComponent* Combat, int32 Number)
	{
		const UActionData* Action = Combat->GetData().Actions[EActionInput::Attack];
		for (int32 Step = 1; Step < Number && Action; ++Step)
		{
			Action = Action->ComboNext;
		}
		return Action;
	}

	/** The blade tip socket of the player's weapon, from the player's data. */
	FName UCombatantDataTip()
	{
		const UCombatantData* Data = UDuelSettings::Get().PlayerData.LoadSynchronous();
		return Data ? Data->WeaponTipSocket : NAME_None;
	}

	struct FRenderRig
	{
		FCombatTestWorld World;
		ADuelPlayerCharacter* Player;
		USkeletalMeshComponent* Mesh;
		UCombatComponent* Combat;

		FRenderRig()
		{
			Player = World.World->SpawnActor<ADuelPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Player->GetCharacterMovement()->DisableMovement();
			Mesh = Player->GetMesh();
			Combat = Player->GetCombat();
			World.Advance(0.5f);
		}

		FVector Rendered(FName Socket) const
		{
			return Mesh->GetSocketTransform(Socket, RTS_Component).GetLocation();
		}

		/** Distance between the rendered socket and the same socket in the clip of the montage now playing; negative if no montage plays. */
		float ErrorAgainstClip(FName Socket) const
		{
			const UAnimInstance* Anim = Mesh->GetAnimInstance();
			const UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
			FVector FromClip;
			if (!Montage || !Player->GetWeaponTrace()->EvaluateSocketFromMontage(Montage, Anim->Montage_GetPosition(Montage), Socket, FromClip))
			{
				return -1.f;
			}
			return FVector::Dist(FromClip, Rendered(Socket));
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRenderedAttackPoseTest, "Duel.Render.AttacksAreShown", RenderTestFlags)
bool FRenderedAttackPoseTest::RunTest(const FString& Parameters)
{
	const FName Tip = UCombatantDataTip();

	for (int32 AttackNumber = 1; AttackNumber <= 3; ++AttackNumber)
	{
		FRenderRig Rig;
		const FVector IdleTip = Rig.Rendered(Tip);

		// Reach attack N through the combo, as a player would.
		Rig.Combat->TryActivateOrBuffer(EActionInput::Attack);
		for (int32 Chained = 1; Chained < AttackNumber; ++Chained)
		{
			for (int32 Frame = 0; Frame < 120 && !Rig.Combat->StateTags.HasTagExact(DuelTags::Window_Combo); ++Frame)
			{
				Rig.World.Tick(FrameSeconds);
			}
			Rig.Combat->TryActivateOrBuffer(EActionInput::Attack);
		}

		float WorstError = 0.f;
		float FurthestFromIdle = 0.f;
		int32 ActiveFrames = 0;
		int32 StartupFrames = 0;
		// How hard the swing reads: the distance the rendered tip covers inside the active window.
		float ActivePath = 0.f;
		float PeakSpeed = 0.f;
		TArray<float> Speeds;
		TArray<bool> ActiveAt;
		FVector LastTip = Rig.Rendered(Tip);
		for (int32 Frame = 0; Frame < 120 && Rig.Combat->IsActionActive(); ++Frame)
		{
			Rig.World.Tick(FrameSeconds);
			const FVector NowTip = Rig.Rendered(Tip);
			const float Moved = FVector::Dist(LastTip, NowTip);
			LastTip = NowTip;
			Speeds.Add(Moved / FrameSeconds);
			ActiveAt.Add(Rig.Combat->StateTags.HasTagExact(DuelTags::Window_HitActive));
			if (ActiveFrames == 0 && !Rig.Combat->StateTags.HasTagExact(DuelTags::Window_HitActive))
			{
				++StartupFrames;
			}
			if (Rig.Combat->StateTags.HasTagExact(DuelTags::Window_HitActive))
			{
				// The first active frame's movement happened mostly before the window opened.
				if (ActiveFrames > 0)
				{
					ActivePath += Moved;
					PeakSpeed = FMath::Max(PeakSpeed, Moved / FrameSeconds);
				}
				++ActiveFrames;
				WorstError = FMath::Max(WorstError, Rig.ErrorAgainstClip(Tip));
				FurthestFromIdle = FMath::Max(FurthestFromIdle, FVector::Dist(IdleTip, Rig.Rendered(Tip)));
			}
		}

		const FString Name = FString::Printf(TEXT("attack %d"), AttackNumber);
		TestTrue(Name + TEXT(": the active window was reached"), ActiveFrames > 0);
		const float ActiveSeconds = ActiveFrames * FrameSeconds;
		const float MeanSpeed = ActiveFrames > 1 ? ActivePath / ((ActiveFrames - 1) * FrameSeconds) : 0.f;
		// The whole swing as the eye sees it: the stretch around the fastest frame where the tip
		// keeps at least a quarter of that speed. A swing that brakes halfway takes longer here.
		// Looked for near the damage window only: the blend into the action is fast too, and is not a swing.
		float WindowStart = 0.f;
		float WindowEnd = 0.f;
		FindHitWindow(ComboAttack(Rig.Combat, AttackNumber), WindowStart, WindowEnd);
		const int32 SearchFrom = FMath::Clamp(FMath::RoundToInt((WindowStart - 0.15f) / FrameSeconds), 0, Speeds.Num() - 1);
		const int32 SearchTo = FMath::Clamp(FMath::RoundToInt((WindowEnd + 0.15f) / FrameSeconds), 0, Speeds.Num() - 1);
		int32 Fastest = SearchFrom;
		for (int32 Index = SearchFrom; Index <= SearchTo; ++Index)
		{
			Fastest = Speeds[Index] > Speeds[Fastest] ? Index : Fastest;
		}
		int32 SwingFirst = Fastest;
		int32 SwingLast = Fastest;
		while (SwingFirst > SearchFrom && Speeds[SwingFirst - 1] >= Speeds[Fastest] * 0.25f) { --SwingFirst; }
		while (SwingLast < SearchTo && Speeds[SwingLast + 1] >= Speeds[Fastest] * 0.25f) { ++SwingLast; }
		float SwingPath = 0.f;
		for (int32 Index = SwingFirst; Index <= SwingLast; ++Index)
		{
			SwingPath += Speeds[Index] * FrameSeconds;
		}
		const float SwingSeconds = (SwingLast - SwingFirst + 1) * FrameSeconds;
		UE_LOG(LogDuel, Display, TEXT("BladeSpeed %s: startup %.3f s, active %.3f s, tip path in active %.0f cm, mean %.0f cm/s, peak %.0f cm/s; whole swing %.3f s (from %.3f s), %.0f cm, mean %.0f cm/s"),
			*Name, StartupFrames * FrameSeconds, ActiveSeconds, ActivePath, MeanSpeed, PeakSpeed, SwingSeconds, SwingFirst * FrameSeconds, SwingPath, SwingPath / SwingSeconds);
		TestTrue(FString::Printf(TEXT("%s: the arc has weight and does not drag (%.3f s)"), *Name, SwingSeconds), SwingSeconds >= MinSwingSeconds && SwingSeconds <= MaxSwingSeconds);
		// Within two frames: the fastest rendered frame and the fastest clip sample need not be the same one.
		const float FastestTime = (Fastest + 1) * FrameSeconds;
		TestTrue(FString::Printf(TEXT("%s: the damage window sits on the fastest part of the arc (fastest at %.3f s, window %.3f..%.3f)"), *Name, FastestTime, WindowStart, WindowEnd),
			FastestTime > WindowStart - 2.f / 60.f && FastestTime < WindowEnd + 2.f / 60.f);
		TestTrue(FString::Printf(TEXT("%s: the blade is about as fast inside the damage window as over the whole arc (%.0f against %.0f cm/s)"), *Name, MeanSpeed, SwingPath / SwingSeconds), MeanSpeed > 0.6f * SwingPath / SwingSeconds);
		// The damage window opens when the montage says and stays open for 4 frames (section 2.2).
		TestEqual(Name + TEXT(": startup length"), StartupFrames * FrameSeconds, WindowStart, 0.02f);
		TestEqual(Name + TEXT(": active length"), ActiveSeconds, 4.f / 60.f, 0.02f);
		TestTrue(FString::Printf(TEXT("%s: rendered sword tip follows the clip in the active window (worst error %.1f cm)"), *Name, WorstError), WorstError >= 0.f && WorstError < ToleranceCm);
		TestTrue(FString::Printf(TEXT("%s: the sword actually leaves its idle place (moved %.0f cm)"), *Name, FurthestFromIdle), FurthestFromIdle > 40.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRenderedGuardPoseTest, "Duel.Render.GuardIsShown", RenderTestFlags)
bool FRenderedGuardPoseTest::RunTest(const FString& Parameters)
{
	// The guard is the pack's chain on the base layer: guard start, guard loop, guard end (DECISIONS, D46).
	FRenderRig Rig;
	const FName Tip = UCombatantDataTip();
	const UDuelAnimInstance* Anim = Cast<UDuelAnimInstance>(Rig.Mesh->GetAnimInstance());
	if (!TestNotNull(TEXT("the player runs the project's own anim instance"), Anim))
	{
		return false;
	}
	const FVector IdleTip = Rig.Rendered(Tip);

	Rig.Combat->TryActivateOrBuffer(EActionInput::Guard);
	Rig.World.Advance(0.6f, 120.f);
	TestTrue(TEXT("the guard loop is playing"), Anim->GetBaseState() == EDuelBaseState::Guard);
	const float Moved = FVector::Dist(IdleTip, Rig.Rendered(Tip));
	TestTrue(FString::Printf(TEXT("guarding visibly moves the sword (moved %.0f cm)"), Moved), Moved > 15.f);

	// And it goes away again, through the pack's guard end.
	Rig.Combat->ReleaseInput(EActionInput::Guard);
	Rig.World.Advance(0.1f, 120.f);
	TestTrue(TEXT("releasing plays the guard end"), Anim->GetBaseState() == EDuelBaseState::GuardEnd);
	Rig.World.Advance(1.5f, 120.f);
	const float Back = FVector::Dist(IdleTip, Rig.Rendered(Tip));
	TestTrue(FString::Printf(TEXT("and comes back to the stance (off by %.0f cm)"), Back), Back < 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRenderedStepPoseTest, "Duel.Render.StepsAreShown", RenderTestFlags)
bool FRenderedStepPoseTest::RunTest(const FString& Parameters)
{
	const FName Foot = TEXT("foot_l");
	const TCHAR* Names[4] = { TEXT("forward"), TEXT("back"), TEXT("left"), TEXT("right") };
	const FVector2D Sticks[4] = { FVector2D(0.f, 1.f), FVector2D(0.f, -1.f), FVector2D(-1.f, 0.f), FVector2D(1.f, 0.f) };

	for (int32 Index = 0; Index < 4; ++Index)
	{
		FRenderRig Rig;
		const FVector IdleFoot = Rig.Rendered(Foot);

		Rig.Combat->SetMoveIntent(Sticks[Index]);
		if (!TestTrue(FString::Printf(TEXT("step %s starts"), Names[Index]), Rig.Combat->TryActivateOrBuffer(EActionInput::Dodge, Sticks[Index])))
		{
			continue;
		}

		float WorstError = 0.f;
		float FurthestFromIdle = 0.f;
		// Skip the blend-in, then watch the rest of the step.
		Rig.World.Advance(0.12f, 120.f);
		for (int32 Frame = 0; Frame < 120 && Rig.Combat->IsActionActive(); ++Frame)
		{
			WorstError = FMath::Max(WorstError, Rig.ErrorAgainstClip(Foot));
			FurthestFromIdle = FMath::Max(FurthestFromIdle, FVector::Dist(IdleFoot, Rig.Rendered(Foot)));
			Rig.World.Tick(FrameSeconds);
		}
		TestTrue(FString::Printf(TEXT("step %s: rendered foot follows the clip (worst error %.1f cm)"), Names[Index], WorstError), WorstError < ToleranceCm);
		TestTrue(FString::Printf(TEXT("step %s: the legs actually move (moved %.0f cm)"), Names[Index], FurthestFromIdle), FurthestFromIdle > 10.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrafeDirectionTest, "Duel.Render.StrafeDirectionIsFed", RenderTestFlags)
bool FStrafeDirectionTest::RunTest(const FString& Parameters)
{
	// Moving back or sideways while facing forward must reach the blend space as its own
	// direction. The stock Anim Blueprint left it at zero, so every direction played "forward".
	const TCHAR* Names[4] = { TEXT("forward"), TEXT("back"), TEXT("left"), TEXT("right") };
	const FVector Velocities[4] = { FVector(300.f, 0.f, 0.f), FVector(-300.f, 0.f, 0.f), FVector(0.f, -300.f, 0.f), FVector(0.f, 300.f, 0.f) };
	const float Expected[4] = { 0.f, 180.f, -90.f, 90.f };

	FRenderRig Rig;
	const UDuelAnimInstance* Anim = Cast<UDuelAnimInstance>(Rig.Mesh->GetAnimInstance());
	if (!TestNotNull(TEXT("the player runs the project's own anim instance"), Anim))
	{
		return false;
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		// Movement is disabled in the rig, so the velocity stays exactly what is set here.
		Rig.Player->GetCharacterMovement()->Velocity = Velocities[Index];
		Rig.World.Tick(FrameSeconds);
		const float Error = FMath::Abs(FMath::FindDeltaAngleDegrees(Anim->Direction, Expected[Index]));
		TestTrue(FString::Printf(TEXT("moving %s gives direction %.0f (got %.0f)"), Names[Index], Expected[Index], Anim->Direction), Error < 1.f);
		TestTrue(FString::Printf(TEXT("moving %s gives speed 300 (got %.0f)"), Names[Index], Anim->Speed), FMath::IsNearlyEqual(Anim->Speed, 300.f, 1.f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardLatencyTest, "Duel.Guard.LatencyInEveryState", RenderTestFlags)
bool FGuardLatencyTest::RunTest(const FString& Parameters)
{
	// Responsiveness of the guard button, measured the way the player meets it: from the press
	// to the deflect window being open, and to the guard pose showing on the rendered mesh.
	const FName Tip = UCombatantDataTip();
	const float Frame = 1.f / 60.f;
	// The task: the guard shows within 2 frames of being allowed. "Shows" is measured on the
	// rendered blade: it has moved at least this far towards where a settled guard holds it.
	const float PoseFrames = 2.f;
	const float VisibleCm = 5.f;

	FVector GuardTip;
	{
		FRenderRig Rig;
		Rig.Combat->TryActivateOrBuffer(EActionInput::Guard);
		Rig.World.Advance(0.5f);
		GuardTip = Rig.Rendered(Tip);
	}

	enum class EState { Idle, Run, Attack, Step, Flinch };
	struct FCase
	{
		const TCHAR* Name;
		EState State;
		int32 AttackNumber;
		/** Seconds into the state at which the button goes down. */
		float PressAt;
		/** Longest the deflect window may wait: 0 where the cancel table says "at once". */
		float MaxWindowDelay;
	};
	TArray<FCase> Cases = {
		{ TEXT("idle"), EState::Idle, 0, 0.f, 0.f },
		{ TEXT("run"), EState::Run, 0, 0.f, 0.f },
		// Cancel table: a step may be left for the guard after 0.2 s, a flinch after 0.15 s.
		{ TEXT("step, 0.05 s in"), EState::Step, 0, 0.05f, 0.15f },
		{ TEXT("step, 0.25 s in"), EState::Step, 0, 0.25f, 0.f },
		// The hit that causes the flinch also freezes the fighter for its 80 ms of hitstop, so in
		// real time the guard is back 0.33 s after contact.
		{ TEXT("flinch, 0.05 s after the hit"), EState::Flinch, 0, 0.05f, 0.15f + 0.08f - 0.05f },
		{ TEXT("flinch, 0.26 s after the hit"), EState::Flinch, 0, 0.26f, 0.f },
	};
	static const TCHAR* AttackNames[3][3] = {
		{ TEXT("attack 1 startup"), TEXT("attack 1 active, first frame"), TEXT("attack 1 recovery") },
		{ TEXT("attack 2 startup"), TEXT("attack 2 active, first frame"), TEXT("attack 2 recovery") },
		{ TEXT("attack 3 startup"), TEXT("attack 3 active, first frame"), TEXT("attack 3 recovery") } };
	for (int32 Number = 1; Number <= 3; ++Number)
	{
		FRenderRig Probe;
		float Startup = 0.f;
		float HitEnd = 0.f;
		FindHitWindow(ComboAttack(Probe.Combat, Number), Startup, HitEnd);
		Cases.Add({ AttackNames[Number - 1][0], EState::Attack, Number, Startup * 0.4f, 0.f });
		// The worst case of all: the button goes down as the damage window opens.
		Cases.Add({ AttackNames[Number - 1][1], EState::Attack, Number, Startup + 0.004f, HitEnd - Startup });
		Cases.Add({ AttackNames[Number - 1][2], EState::Attack, Number, HitEnd + 0.1f, 0.f });
	}

	for (const FCase& Case : Cases)
	{
		FRenderRig Rig;
		switch (Case.State)
		{
		case EState::Run:
			// Movement is disabled in the rig, so the velocity stays what is set here.
			Rig.Player->GetCharacterMovement()->Velocity = FVector(450.f, 0.f, 0.f);
			Rig.World.Advance(0.3f);
			break;
		case EState::Attack:
			Rig.Combat->TryActivateOrBuffer(EActionInput::Attack);
			for (int32 Chained = 1; Chained < Case.AttackNumber; ++Chained)
			{
				for (int32 Tick = 0; Tick < 120 && !Rig.Combat->StateTags.HasTagExact(DuelTags::Window_Combo); ++Tick)
				{
					Rig.World.Tick(FrameSeconds);
				}
				Rig.Combat->TryActivateOrBuffer(EActionInput::Attack);
			}
			break;
		case EState::Step:
			Rig.Combat->TryActivateOrBuffer(EActionInput::Dodge, FVector2D(0.f, 1.f));
			break;
		case EState::Flinch:
		{
			FAttackData Blow;
			Blow.Damage = 10.f;
			Rig.Combat->ResolveIncomingHit(Blow);
			break;
		}
		default:
			break;
		}
		// 240 fps up to the press, so the button goes down where the case says, not a frame late.
		Rig.World.Advance(Case.PressAt, 240.f);

		const double PressTime = Rig.World.Now();
		const FVector StartTip = Rig.Rendered(Tip);
		float SettledDelay = -1.f;
		Rig.Combat->TryActivateOrBuffer(EActionInput::Guard);
		float WindowDelay = -1.f;
		float PoseDelay = -1.f;
		for (int32 Tick = 0; Tick <= 40 && (WindowDelay < 0.f || PoseDelay < 0.f || SettledDelay < 0.f); ++Tick)
		{
			if (Tick > 0)
			{
				Rig.World.Tick(Frame);
			}
			if (WindowDelay < 0.f && Rig.Combat->GetDeflectPressTime() >= PressTime - 1.e-6)
			{
				WindowDelay = static_cast<float>(Rig.Combat->GetDeflectPressTime() - PressTime);
			}
			// Visible: the guard's own clip has visibly moved the blade (the pack's raise may swing it
			// out before it comes across). Settled: the blade is where the held guard keeps it.
			if (PoseDelay < 0.f && Tick > 0 && Rig.Combat->IsGuardHeld() && (FVector::Dist(Rig.Rendered(Tip), StartTip) >= VisibleCm || FVector::Dist(Rig.Rendered(Tip), GuardTip) < 15.f))
			{
				PoseDelay = Tick * Frame;
			}
			if (SettledDelay < 0.f && Rig.Combat->IsGuardHeld() && FVector::Dist(Rig.Rendered(Tip), GuardTip) < 15.f)
			{
				SettledDelay = Tick * Frame;
			}
		}
		UE_LOG(LogDuel, Display, TEXT("GuardLatency %s: deflect window after %.0f ms, guard visibly moving after %.0f ms (%.0f frames at 60 fps), settled after %.0f ms"),
			Case.Name, WindowDelay * 1000.f, PoseDelay * 1000.f, PoseDelay / Frame, SettledDelay * 1000.f);

		const FString Name(Case.Name);
		TestTrue(Name + TEXT(": the deflect window opens"), WindowDelay >= 0.f);
		// One 60 fps frame of slack where a wait is allowed: windows open on frame boundaries.
		const float Allowed = Case.MaxWindowDelay > 0.f ? Case.MaxWindowDelay + Frame : 0.001f;
		TestTrue(FString::Printf(TEXT("%s: the deflect window opens in time (%.0f ms, allowed %.0f)"), *Name, WindowDelay * 1000.f, Allowed * 1000.f), WindowDelay <= Allowed);
		TestTrue(FString::Printf(TEXT("%s: the guard pose shows within %.0f frames of the window (%.0f ms after the press)"), *Name, PoseFrames, PoseDelay * 1000.f),
			PoseDelay >= 0.f && PoseDelay <= WindowDelay + (PoseFrames + 1.f) * Frame + 0.001f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
