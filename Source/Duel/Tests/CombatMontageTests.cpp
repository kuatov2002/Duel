#include "Tests/CombatTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Combat/ActionData.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Combat/OutcomeFlash.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Game/DuelPlayerCharacter.h"
#include "Greybox/GreyboxBoss.h"
#include "GameFramework/CharacterMovementComponent.h"

// These tests run the real player character with its real montages and data assets. They
// check the content as much as the code: a window dragged to the wrong place fails here.

namespace
{
	constexpr EAutomationTestFlags MontageTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	ADuelPlayerCharacter* SpawnPlayer(FCombatTestWorld& World)
	{
		ADuelPlayerCharacter* Player = World.World->SpawnActor<ADuelPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		// No floor in the test world: keep the character where it is instead of letting it fall.
		Player->GetCharacterMovement()->DisableMovement();
		// Let the animation instance settle into its idle pose.
		World.Advance(0.5f);
		return Player;
	}

	/** Seconds from the start of an action during which a tag was present, sampled every frame. */
	struct FTagSpan
	{
		float First = -1.f;
		float Last = -1.f;
		void Mark(float Time)
		{
			First = First < 0.f ? Time : First;
			Last = Time;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAttackMontageWindowsTest, "Duel.Montage.LightAttackWindows", MontageTestFlags)
bool FAttackMontageWindowsTest::RunTest(const FString& Parameters)
{
	FCombatTestWorld World;
	ADuelPlayerCharacter* Player = SpawnPlayer(World);
	UCombatComponent* Combat = Player->GetCombat();

	if (!TestTrue(TEXT("the light attack starts"), Combat->TryActivateOrBuffer(EActionInput::Attack)))
	{
		return false;
	}

	const float Fps = 240.f;
	const float Frame = 1.f / Fps;
	TMap<FGameplayTag, FTagSpan> Spans;
	float ActionEnd = -1.f;
	bool bGuardCancelDuringActive = false;
	for (float Time = Frame; Time < 1.f; Time += Frame)
	{
		World.Tick(Frame);
		if (!Combat->IsActionActive())
		{
			ActionEnd = Time;
			break;
		}
		for (const FGameplayTag& Tag : Combat->StateTags)
		{
			Spans.FindOrAdd(Tag).Mark(Time);
		}
		// Section 2.2: startup 11 frames, active 4. Mid-active is 13 frames in.
		if (Time > 12.f / 60.f && Time < 14.f / 60.f)
		{
			bGuardCancelDuringActive |= Combat->StateTags.HasTagExact(DuelTags::Window_Cancel_Guard) || Combat->StateTags.HasTagExact(DuelTags::Window_Cancel_Dodge);
		}
	}

	const float Tolerance = 0.012f; // a couple of 240 fps frames
	const float Startup = 11.f / 60.f;
	const float HitEnd = 15.f / 60.f;

	TestFalse(TEXT("no guard or dodge cancel on active frames"), bGuardCancelDuringActive);
	TestEqual(TEXT("guard cancel is open from the first frame"), Spans.FindOrAdd(DuelTags::Window_Cancel_Guard).First, Frame, Tolerance);
	TestEqual(TEXT("buffer opens with the active frames"), Spans.FindOrAdd(DuelTags::Window_BufferOpen).First, Startup, Tolerance);
	TestEqual(TEXT("jump cancel opens after the active frames"), Spans.FindOrAdd(DuelTags::Window_Cancel_Jump).First, HitEnd, Tolerance);
	TestEqual(TEXT("combo window opens early in the recovery"), Spans.FindOrAdd(DuelTags::Window_Combo).First, HitEnd + 0.08f, Tolerance);
	TestEqual(TEXT("heal cancel opens halfway through the recovery"), Spans.FindOrAdd(DuelTags::Window_Cancel_Heal).First, HitEnd + (35.f / 60.f - HitEnd) * 0.5f, Tolerance);
	const UAnimMontage* Montage = Combat->GetData().Actions[EActionInput::Attack]->Montage;
	TestTrue(FString::Printf(TEXT("the attack lasts about 35 frames (ended at %.3f s, blend out %.2f s, trigger %.2f, length %.3f)"), ActionEnd, Montage->BlendOut.GetBlendTime(), Montage->BlendOutTriggerTime, Montage->GetPlayLength()), ActionEnd > 0.56f && ActionEnd < 0.60f);
	TestFalse(TEXT("no window survives the action"), Combat->StateTags.HasTagExact(DuelTags::Window_Combo) || Combat->StateTags.HasTagExact(DuelTags::Window_BufferOpen));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStepMontageWindowsTest, "Duel.Montage.StepWindows", MontageTestFlags)
bool FStepMontageWindowsTest::RunTest(const FString& Parameters)
{
	FCombatTestWorld World;
	ADuelPlayerCharacter* Player = SpawnPlayer(World);
	UCombatComponent* Combat = Player->GetCombat();

	if (!TestTrue(TEXT("the step starts"), Combat->TryActivateOrBuffer(EActionInput::Dodge)))
	{
		return false;
	}

	const float Frame = 1.f / 240.f;
	TMap<FGameplayTag, FTagSpan> Spans;
	float ActionEnd = -1.f;
	for (float Time = Frame; Time < 1.f; Time += Frame)
	{
		World.Tick(Frame);
		if (!Combat->IsActionActive())
		{
			ActionEnd = Time;
			break;
		}
		for (const FGameplayTag& Tag : Combat->StateTags)
		{
			Spans.FindOrAdd(Tag).Mark(Time);
		}
	}

	const float Tolerance = 0.012f;
	// Section 2.5: i-frames from frame 2 to frame 10; follow-ups per the cancel table.
	TestEqual(TEXT("i-frames start"), Spans.FindOrAdd(DuelTags::State_Invulnerable).First, 2.f / 60.f, Tolerance);
	TestEqual(TEXT("i-frames end"), Spans.FindOrAdd(DuelTags::State_Invulnerable).Last, 10.f / 60.f, Tolerance);
	TestEqual(TEXT("guard after 0.2 s"), Spans.FindOrAdd(DuelTags::Window_Cancel_Guard).First, 0.20f, Tolerance);
	TestEqual(TEXT("attack after 0.3 s"), Spans.FindOrAdd(DuelTags::Window_Cancel_Attack).First, 0.30f, Tolerance);
	TestEqual(TEXT("dodge after 0.35 s"), Spans.FindOrAdd(DuelTags::Window_Cancel_Dodge).First, 0.35f, Tolerance);
	TestTrue(TEXT("the step lasts about 0.45 s"), ActionEnd > 0.43f && ActionEnd < 0.47f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponTraceFrameRateTest, "Duel.Weapon.SameHitsAtAnyFrameRate", MontageTestFlags)
bool FWeaponTraceFrameRateTest::RunTest(const FString& Parameters)
{
	TArray<float> HitTimes;
	for (const float Fps : { 30.f, 60.f, 144.f })
	{
		FCombatTestWorld World;
		ADuelPlayerCharacter* Player = SpawnPlayer(World);
		UCombatComponent* Target = World.SpawnFighter(FVector(110.f, 0.f, 0.f), 180.f);

		TArray<double> Hits;
		Target->OnHitResolved.AddLambda([&Hits](const FHitResolution& Resolution) { Hits.Add(Resolution.HitTime); });

		const double StartTime = World.Now();
		Player->GetCombat()->TryActivateOrBuffer(EActionInput::Attack);
		World.Advance(1.f, Fps);

		// One swing, one hit, at every frame rate.
		if (TestEqual(FString::Printf(TEXT("%.0f fps: hits"), Fps), Hits.Num(), 1))
		{
			const float HitTime = static_cast<float>(Hits[0] - StartTime);
			HitTimes.Add(HitTime);
			// Contact must fall inside the hit window (11 to 15 frames in), not on a frame boundary after it.
			TestTrue(FString::Printf(TEXT("%.0f fps: contact at %.3f s is inside the hit window"), Fps, HitTime), HitTime > 11.f / 60.f - 0.01f && HitTime < 15.f / 60.f + 0.01f);
		}
		TestEqual(FString::Printf(TEXT("%.0f fps: damage"), Fps), Target->GetHealth(), 80.f);
	}

	if (HitTimes.Num() == 3)
	{
		const float Spread = FMath::Max3(HitTimes[0], HitTimes[1], HitTimes[2]) - FMath::Min3(HitTimes[0], HitTimes[1], HitTimes[2]);
		// The blade is sampled from the animation on the same grid at every frame rate, so
		// contact lands within one grid step (about 2 ms of real time) whatever the frame rate.
		TestTrue(FString::Printf(TEXT("contact time agrees across frame rates (spread %.1f ms; %.4f, %.4f, %.4f s)"), Spread * 1000.f, HitTimes[0], HitTimes[1], HitTimes[2]), Spread < 0.005f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponTraceWallTest, "Duel.Weapon.NoHitThroughWall", MontageTestFlags)
bool FWeaponTraceWallTest::RunTest(const FString& Parameters)
{
	FCombatTestWorld World;
	ADuelPlayerCharacter* Player = SpawnPlayer(World);
	UCombatComponent* Target = World.SpawnFighter(FVector(110.f, 0.f, 0.f), 180.f);

	// A thin wall between them. The blade reaches through it; the hit must not.
	AActor* Wall = World.World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
	Box->SetBoxExtent(FVector(2.f, 200.f, 200.f));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetRootComponent(Box);
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(60.f, 0.f, 0.f));

	Player->GetCombat()->TryActivateOrBuffer(EActionInput::Attack);
	World.Advance(1.f);
	TestEqual(TEXT("no damage through the wall"), Target->GetHealth(), 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponTraceFloorTest, "Duel.Weapon.HitsTargetStandingOnFloor", MontageTestFlags)
bool FWeaponTraceFloorTest::RunTest(const FString& Parameters)
{
	FCombatTestWorld World;
	ADuelPlayerCharacter* Player = SpawnPlayer(World);

	// The cube's origin is at its feet, exactly on the floor's surface. The wall check must not
	// mistake that floor for a wall between the fighters.
	const float FloorZ = -96.f;
	AActor* Floor = World.World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
	Box->SetBoxExtent(FVector(2000.f, 2000.f, 50.f));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Floor->SetRootComponent(Box);
	Box->RegisterComponent();
	Floor->SetActorLocation(FVector(0.f, 0.f, FloorZ - 50.f));

	AGreyboxBoss* Boss = World.World->SpawnActor<AGreyboxBoss>(FVector(160.f, 0.f, FloorZ), FRotator(0.f, 180.f, 0.f));
	TArray<EHitOutcome> Outcomes;
	Boss->GetCombat()->OnHitResolved.AddLambda([&Outcomes](const FHitResolution& Resolution) { Outcomes.Add(Resolution.Outcome); });

	Player->GetCombat()->TryActivateOrBuffer(EActionInput::Attack);
	World.Advance(0.5f);
	// The cube guards while it waits, so the blade lands on its block: what matters here is
	// that it lands at all.
	if (TestEqual(TEXT("the blade reaches the cube standing on the floor"), Outcomes.Num(), 1))
	{
		TestOutcome(*this, TEXT("on its guard"), Outcomes[0], EHitOutcome::Guard);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeOnCubeFeedbackTest, "Duel.Weapon.StrikeOnCubeIsFelt", MontageTestFlags)
bool FStrikeOnCubeFeedbackTest::RunTest(const FString& Parameters)
{
	// Section 8: a light hit on the body stops both fighters for 50 ms, a hit on the block for 30 ms.
	// The cube must visibly take the blow even under super armor.
	for (const bool bOnGuard : { false, true })
	{
		const FString Name = bOnGuard ? TEXT("on guard") : TEXT("on body, super armor");
		FCombatTestWorld World;
		ADuelPlayerCharacter* Player = SpawnPlayer(World);
		AGreyboxBoss* Boss = World.World->SpawnActor<AGreyboxBoss>(FVector(160.f, 0.f, -96.f), FRotator(0.f, 180.f, 0.f));
		UCombatComponent* BossCombat = Boss->GetCombat();
		if (!bOnGuard)
		{
			// What the cube is like in the middle of its own attack.
			BossCombat->HoldGuard(false);
			BossCombat->StateTags.AddTag(DuelTags::State_SuperArmor);
		}
		const EHitOutcome Expected = bOnGuard ? EHitOutcome::Guard : EHitOutcome::Hit;
		const float ExpectedStop = bOnGuard ? 0.03f : 0.05f;
		TestEqual(Name + TEXT(": hitstop in the cube's data"), BossCombat->GetData().Feedback[Expected].Hitstop, ExpectedStop);

		TArray<EHitOutcome> Outcomes;
		BossCombat->OnHitResolved.AddLambda([&Outcomes](const FHitResolution& Resolution) { Outcomes.Add(Resolution.Outcome); });
		Player->GetCombat()->TryActivateOrBuffer(EActionInput::Attack);

		const float Frame = 1.f / 240.f;
		float Stopped = 0.f;
		float BossStopped = 0.f;
		float WorstJolt = 0.f;
		bool bFlashAtBlade = false;
		for (int32 Index = 0; Index < 120; ++Index)
		{
			World.Tick(Frame);
			Stopped += Player->GetCombat()->IsInHitstop() ? Frame : 0.f;
			BossStopped += BossCombat->IsInHitstop() ? Frame : 0.f;
			WorstJolt = FMath::Max(WorstJolt, Boss->GetJoltDistance());
			for (TActorIterator<AOutcomeFlash> It(World.World); It; ++It)
			{
				// At the height the blade crossed the cube, not at the cube's feet.
				bFlashAtBlade |= It->GetActorLocation().Z > Boss->GetActorLocation().Z + 40.f;
			}
		}
		if (TestEqual(Name + TEXT(": one blow landed"), Outcomes.Num(), 1))
		{
			TestOutcome(*this, *Name, Outcomes[0], Expected);
		}
		TestEqual(Name + TEXT(": the player's own strike stops the player"), Stopped, ExpectedStop, 0.01f);
		TestEqual(Name + TEXT(": and the cube"), BossStopped, ExpectedStop, 0.01f);
		TestTrue(FString::Printf(TEXT("%s: the cube is knocked back (%.0f cm)"), *Name, WorstJolt), WorstJolt > 5.f);
		TestTrue(Name + TEXT(": the flash is where the blade touched"), bFlashAtBlade);
		TestFalse(Name + TEXT(": the cube springs back"), Boss->GetJoltDistance() > 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNothingStartsInTheAirTest, "Duel.Combat.NothingStartsInTheAir", MontageTestFlags)
bool FNothingStartsInTheAirTest::RunTest(const FString& Parameters)
{
	FCombatTestWorld World;
	ADuelPlayerCharacter* Player = SpawnPlayer(World);
	UCombatComponent* Combat = Player->GetCombat();
	UCombatComponent* Enemy = World.SpawnFighter(FVector(110.f, 0.f, 0.f), 180.f);
	FAttackData Blow;
	Blow.Instigator = Enemy->GetOwner();

	// The air row of the cancel table (DECISIONS, D16).
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	TestFalse(TEXT("no attack in the air"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestFalse(TEXT("no step in the air"), Combat->TryActivateOrBuffer(EActionInput::Dodge, FVector2D(0.f, 1.f)));
	TestFalse(TEXT("no heal in the air"), Combat->TryActivateOrBuffer(EActionInput::Heal));
	TestFalse(TEXT("nothing started"), Combat->IsActionActive());
	TestEqual(TEXT("and nothing was queued for the landing"), Combat->GetNumBufferedInputs(), 0);

	Combat->TryActivateOrBuffer(EActionInput::Guard);
	TestFalse(TEXT("no guard in the air"), Combat->IsGuardHeld());
	TestOutcome(*this, TEXT("a press in the air deflects nothing"), Combat->ResolveIncomingHit(Blow).Outcome, EHitOutcome::Hit);

	// Still holding the button on the ground: a plain guard, no deflect window from the press in the air.
	Player->GetCharacterMovement()->DisableMovement();
	World.Advance(0.6f);
	TestTrue(TEXT("the held guard comes up on landing"), Combat->IsGuardHeld());
	TestOutcome(*this, TEXT("and it is a guard, not a deflect"), Combat->ResolveIncomingHit(Blow).Outcome, EHitOutcome::Guard);
	Combat->ReleaseInput(EActionInput::Guard);

	// A guard raised on the ground does not carry into the air either.
	Combat->TryActivateOrBuffer(EActionInput::Guard);
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	TestOutcome(*this, TEXT("a press on the ground does not deflect in the air"), Combat->ResolveIncomingHit(Blow).Outcome, EHitOutcome::Hit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLandingStopsSlideTest, "Duel.Player.LandingStopsTheSlide", MontageTestFlags)
bool FLandingStopsSlideTest::RunTest(const FString& Parameters)
{
	FCombatTestWorld World;
	ADuelPlayerCharacter* Player = World.World->SpawnActor<ADuelPlayerCharacter>(FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator);
	AActor* Floor = World.World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
	Box->SetBoxExtent(FVector(5000.f, 5000.f, 50.f));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Floor->SetRootComponent(Box);
	Box->RegisterComponent();
	Floor->SetActorLocation(FVector(0.f, 0.f, -50.f));

	// Falls from half a metre at full running speed, nothing held.
	UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
	// No controller possesses the pawn in a test world; movement must be simulated anyway.
	Movement->bRunPhysicsWithNoController = true;
	Movement->SetMovementMode(MOVE_Falling);
	Movement->Velocity = FVector(450.f, 0.f, 0.f);
	float LandedX = 0.f;
	for (int32 Frame = 0; Frame < 240 && Movement->IsFalling(); ++Frame)
	{
		World.Tick(1.f / 120.f);
		LandedX = Player->GetActorLocation().X;
	}
	if (!TestTrue(TEXT("the player landed"), Movement->IsMovingOnGround()))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("touchdown drops most of the speed (%.0f cm/s left)"), Movement->Velocity.Size2D()), Movement->Velocity.Size2D() < 150.f);
	World.Advance(0.5f, 120.f);
	const float Slide = Player->GetActorLocation().X - LandedX;
	TestTrue(FString::Printf(TEXT("the slide after touchdown is short (%.0f cm)"), Slide), Slide < 15.f);
	TestTrue(TEXT("and it ends"), Movement->Velocity.IsNearlyZero(1.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
