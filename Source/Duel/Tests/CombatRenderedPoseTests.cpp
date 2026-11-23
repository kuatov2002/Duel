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
	/** The active window is 67 ms; the visible swing may spill a frame or two around it, not more. */
	constexpr float MaxSwingSeconds = 0.09f;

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
	const FName Tip = TEXT("WeaponTip");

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
		FVector LastTip = Rig.Rendered(Tip);
		for (int32 Frame = 0; Frame < 120 && Rig.Combat->IsActionActive(); ++Frame)
		{
			Rig.World.Tick(FrameSeconds);
			const FVector NowTip = Rig.Rendered(Tip);
			const float Moved = FVector::Dist(LastTip, NowTip);
			LastTip = NowTip;
			Speeds.Add(Moved / FrameSeconds);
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
		int32 Fastest = 0;
		for (int32 Index = 1; Index < Speeds.Num(); ++Index)
		{
			Fastest = Speeds[Index] > Speeds[Fastest] ? Index : Fastest;
		}
		int32 SwingFirst = Fastest;
		int32 SwingLast = Fastest;
		while (SwingFirst > 0 && Speeds[SwingFirst - 1] >= Speeds[Fastest] * 0.25f) { --SwingFirst; }
		while (SwingLast < Speeds.Num() - 1 && Speeds[SwingLast + 1] >= Speeds[Fastest] * 0.25f) { ++SwingLast; }
		float SwingPath = 0.f;
		for (int32 Index = SwingFirst; Index <= SwingLast; ++Index)
		{
			SwingPath += Speeds[Index] * FrameSeconds;
		}
		const float SwingSeconds = (SwingLast - SwingFirst + 1) * FrameSeconds;
		UE_LOG(LogDuel, Display, TEXT("BladeSpeed %s: startup %.3f s, active %.3f s, tip path in active %.0f cm, mean %.0f cm/s, peak %.0f cm/s; whole swing %.3f s (from %.3f s), %.0f cm, mean %.0f cm/s"),
			*Name, StartupFrames * FrameSeconds, ActiveSeconds, ActivePath, MeanSpeed, PeakSpeed, SwingSeconds, SwingFirst * FrameSeconds, SwingPath, SwingPath / SwingSeconds);
		// The arc must be over about when the active frames are. A swing that brakes at the
		// strike and drifts through its second half reads as weak (PLAYTEST_REPORT, blade speed).
		TestTrue(FString::Printf(TEXT("%s: the whole swing is one fast arc (%.3f s)"), *Name, SwingSeconds), SwingSeconds < MaxSwingSeconds);
		// Section 2.2 timings survive whatever the play rates do: startup 11 frames, active 4 (at 60 fps).
		TestEqual(Name + TEXT(": startup length"), StartupFrames * FrameSeconds, 11.f / 60.f, 0.02f);
		TestEqual(Name + TEXT(": active length"), ActiveSeconds, 4.f / 60.f, 0.02f);
		TestTrue(FString::Printf(TEXT("%s: rendered sword tip follows the clip in the active window (worst error %.1f cm)"), *Name, WorstError), WorstError >= 0.f && WorstError < ToleranceCm);
		TestTrue(FString::Printf(TEXT("%s: the sword actually leaves its idle place (moved %.0f cm)"), *Name, FurthestFromIdle), FurthestFromIdle > 40.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRenderedGuardPoseTest, "Duel.Render.GuardIsShown", RenderTestFlags)
bool FRenderedGuardPoseTest::RunTest(const FString& Parameters)
{
	FRenderRig Rig;
	const FName Tip = TEXT("WeaponTip");
	const FVector IdleTip = Rig.Rendered(Tip);

	Rig.Combat->TryActivateOrBuffer(EActionInput::Guard);
	Rig.World.Advance(0.4f, 120.f);

	const float Error = Rig.ErrorAgainstClip(Tip);
	TestTrue(TEXT("a guard pose is playing"), Error >= 0.f);
	TestTrue(FString::Printf(TEXT("rendered sword tip is where the guard pose puts it (error %.1f cm)"), Error), Error >= 0.f && Error < ToleranceCm);
	const float Moved = FVector::Dist(IdleTip, Rig.Rendered(Tip));
	TestTrue(FString::Printf(TEXT("guarding visibly moves the sword (moved %.0f cm)"), Moved), Moved > 15.f);

	// And it goes away again.
	Rig.Combat->ReleaseInput(EActionInput::Guard);
	Rig.World.Advance(0.5f, 120.f);
	const float Back = FVector::Dist(IdleTip, Rig.Rendered(Tip));
	TestTrue(FString::Printf(TEXT("releasing guard returns to idle (off by %.0f cm)"), Back), Back < 10.f);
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

#endif // WITH_DEV_AUTOMATION_TESTS
