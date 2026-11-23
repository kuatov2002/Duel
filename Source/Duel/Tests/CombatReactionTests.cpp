#include "Tests/CombatTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/ActionData.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	constexpr EAutomationTestFlags ReactionTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Two fighters with their own data objects, so a test can give each the rules it needs. */
	struct FReactionRig
	{
		FCombatTestWorld World;
		UCombatComponent* Player;
		UCombatComponent* Boss;
		UCombatantData* PlayerData;
		UCombatantData* BossData;

		FReactionRig()
		{
			World.Advance(1.f);
			// The player is a possessed pawn: a few rules apply to the player only.
			Player = World.SpawnFighter(FVector::ZeroVector, 0.f, APawn::StaticClass());
			World.World->SpawnActor<APlayerController>()->Possess(CastChecked<APawn>(Player->GetOwner()));
			Boss = World.SpawnFighter(FVector(200.f, 0.f, 0.f), 180.f);

			PlayerData = NewObject<UCombatantData>(Player);
			Player->Data = PlayerData;
			BossData = NewObject<UCombatantData>(Boss);
			BossData->Lives = 2;
			BossData->bDiesOnlyByDeathblow = true;
			BossData->PostureBreakDuration = 2.25f;
			BossData->PostureAfterBreakFraction = 0.f;
			Boss->Data = BossData;
			Reset();
		}

		void Reset()
		{
			Player->ReleaseInput(EActionInput::Guard);
			Player->ResetCombatState();
			Boss->ResetCombatState();
		}

		UActionData* MakeAction(UObject* Outer, const TCHAR* Name, FGameplayTag StateTag) const
		{
			UActionData* Action = NewObject<UActionData>(Outer, Name);
			Action->StateTag = StateTag;
			return Action;
		}

		FAttackData From(UCombatComponent* Attacker, float Damage = 20.f) const
		{
			FAttackData Attack;
			Attack.Damage = Damage;
			Attack.Instigator = Attacker->GetOwner();
			return Attack;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitReactionTest, "Duel.Reactions.FlinchAndKnockdown", ReactionTestFlags)
bool FHitReactionTest::RunTest(const FString& Parameters)
{
	FReactionRig Rig;
	UCombatComponent* Player = Rig.Player;
	UActionData* Flinch = Rig.MakeAction(Player, TEXT("Flinch"), DuelTags::State_Flinching);
	UActionData* Knockdown = Rig.MakeAction(Player, TEXT("Knockdown"), DuelTags::State_Flinching);
	UActionData* Attack = Rig.MakeAction(Player, TEXT("Attack"), DuelTags::State_Attacking);
	Rig.PlayerData->FlinchAction = Flinch;
	Rig.PlayerData->KnockdownAction = Knockdown;
	Rig.PlayerData->Actions.Add(EActionInput::Attack, Attack);

	// A light hit flinches and locks input until the flinch opens its cancel windows.
	Player->ResolveIncomingHit(Rig.From(Rig.Boss, 20.f));
	TestTrue(TEXT("light hit: flinch"), Player->GetCurrentAction() == Flinch);
	TestFalse(TEXT("flinch: no attack"), Player->TryActivateOrBuffer(EActionInput::Attack));
	TestFalse(TEXT("flinch: no guard before its window"), Player->TryActivateOrBuffer(EActionInput::Guard));
	Player->ReleaseInput(EActionInput::Guard);
	Player->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestTrue(TEXT("flinch: guard once the window opens"), Player->TryActivateOrBuffer(EActionInput::Guard));

	// A heavy hit knocks down.
	Rig.Reset();
	Player->ResolveIncomingHit(Rig.From(Rig.Boss, 30.f));
	TestTrue(TEXT("heavy hit: knockdown"), Player->GetCurrentAction() == Knockdown);

	// A hit interrupts whatever the fighter was doing and empties its buffer.
	Rig.Reset();
	Player->TryActivateOrBuffer(EActionInput::Attack);
	Player->OpenWindow(DuelTags::Window_BufferOpen);
	Player->TryActivateOrBuffer(EActionInput::Attack);
	Player->ResolveIncomingHit(Rig.From(Rig.Boss, 20.f));
	TestTrue(TEXT("hit interrupts an attack"), Player->GetCurrentAction() == Flinch);
	TestEqual(TEXT("hit empties the buffer"), Player->GetNumBufferedInputs(), 0);
	TestFalse(TEXT("the attack's state tag is gone"), Player->StateTags.HasTagExact(DuelTags::State_Attacking));

	// Super armor: damage, no reaction.
	Rig.Reset();
	Player->StateTags.AddTag(DuelTags::State_SuperArmor);
	Player->ResolveIncomingHit(Rig.From(Rig.Boss, 20.f));
	TestFalse(TEXT("super armor: no reaction"), Player->IsActionActive());
	TestEqual(TEXT("super armor: damage still taken"), Player->GetHealth(), 80.f);

	// Both strike on the same frames: both are damaged, the player is not staggered.
	Rig.Reset();
	Player->TryActivateOrBuffer(EActionInput::Attack);
	Player->OpenWindow(DuelTags::Window_HitActive);
	Player->ResolveIncomingHit(Rig.From(Rig.Boss, 20.f));
	TestTrue(TEXT("trade: the player's attack continues"), Player->GetCurrentAction() == Attack);
	TestEqual(TEXT("trade: the player takes the damage"), Player->GetHealth(), 80.f);

	// The same trade does stagger a fighter who is not the player.
	Rig.BossData->FlinchAction = Rig.MakeAction(Rig.Boss, TEXT("BossFlinch"), DuelTags::State_Flinching);
	Rig.Boss->OpenWindow(DuelTags::Window_HitActive);
	Rig.Boss->ResolveIncomingHit(Rig.From(Player, 20.f));
	TestTrue(TEXT("trade: the other fighter flinches"), Rig.Boss->GetCurrentAction() == Rig.BossData->FlinchAction);

	// Directional reactions: front, back, left, right, chosen by where the attacker stands.
	Rig.Reset();
	const TCHAR* Names[4] = { TEXT("Front"), TEXT("Back"), TEXT("Left"), TEXT("Right") };
	for (const TCHAR* Name : Names)
	{
		Flinch->DirectionalVariants.Add(Rig.MakeAction(Player, Name, DuelTags::State_Flinching));
	}
	const FVector Offsets[4] = { FVector(200, 0, 0), FVector(-200, 0, 0), FVector(0, -200, 0), FVector(0, 200, 0) };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Rig.Reset();
		Rig.Boss->GetOwner()->SetActorLocation(Offsets[Index]);
		Player->ResolveIncomingHit(Rig.From(Rig.Boss, 20.f));
		TestTrue(FString::Printf(TEXT("hit from the %s plays that reaction"), Names[Index]), Player->GetCurrentAction() == Flinch->DirectionalVariants[Index]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeathblowTest, "Duel.Deathblow", ReactionTestFlags)
bool FDeathblowTest::RunTest(const FString& Parameters)
{
	FReactionRig Rig;
	UCombatComponent* Player = Rig.Player;
	UCombatComponent* Boss = Rig.Boss;
	AWorldSettings* WorldSettings = Rig.World.World->GetWorldSettings();

	UActionData* Attack = Rig.MakeAction(Player, TEXT("Attack"), DuelTags::State_Attacking);
	UActionData* Deathblow = Rig.MakeAction(Player, TEXT("Deathblow"), DuelTags::State_Invulnerable);
	Rig.PlayerData->Actions.Add(EActionInput::Attack, Attack);
	Rig.PlayerData->DeathblowAction = Deathblow;

	int32 LivesLost = 0;
	int32 Deaths = 0;
	Boss->OnLifeLost.AddLambda([&LivesLost]() { ++LivesLost; });
	Boss->OnDied.AddLambda([&Deaths]() { ++Deaths; });

	// A boss on its feet cannot be deathblown: the press is an ordinary attack.
	TestNull(TEXT("no target while the boss stands"), Player->FindDeathblowTarget());
	Player->TryActivateOrBuffer(EActionInput::Attack);
	TestTrue(TEXT("ordinary attack"), Player->GetCurrentAction() == Attack);
	TestEqual(TEXT("no life lost"), Boss->GetLivesLeft(), 2);

	// Posture broken: open, but only from close enough and from the front.
	Rig.Reset();
	Boss->AddPosture(100.f, true);
	TestTrue(TEXT("boss is open"), Boss->IsPostureBroken());
	TestTrue(TEXT("in range and facing"), Player->FindDeathblowTarget() == Boss);

	Player->GetOwner()->SetActorLocation(FVector(-150.f, 0.f, 0.f));
	TestNull(TEXT("350 cm is too far"), Player->FindDeathblowTarget());
	Player->GetOwner()->SetActorLocation(FVector::ZeroVector);
	Player->GetOwner()->SetActorRotation(FRotator(0.f, 60.f, 0.f));
	TestNull(TEXT("60 degrees off is outside the 90 degree sector"), Player->FindDeathblowTarget());
	Player->GetOwner()->SetActorRotation(FRotator(0.f, 40.f, 0.f));
	TestTrue(TEXT("40 degrees off is inside it"), Player->FindDeathblowTarget() == Boss);
	Player->GetOwner()->SetActorRotation(FRotator::ZeroRotator);

	// The deathblow: one life, a fresh bar, slow motion that ends on real time.
	TestTrue(TEXT("attack press delivers the deathblow"), Player->TryActivateOrBuffer(EActionInput::Attack));
	TestTrue(TEXT("the player plays the deathblow"), Player->GetCurrentAction() == Deathblow);
	TestEqual(TEXT("one life gone"), Boss->GetLivesLeft(), 1);
	TestEqual(TEXT("phase event"), LivesLost, 1);
	TestEqual(TEXT("health refilled for the next phase"), Boss->GetHealth(), 100.f);
	TestEqual(TEXT("posture cleared"), Boss->GetPosture(), 0.f);
	TestFalse(TEXT("no longer open"), Boss->IsPostureBroken());
	TestFalse(TEXT("not dead"), Boss->IsDead());
	TestEqual(TEXT("slow motion"), WorldSettings->GetEffectiveTimeDilation(), 0.3f);
	TestOutcome(*this, TEXT("the player cannot be hit during the deathblow"), Player->ResolveIncomingHit(Rig.From(Boss)).Outcome, EHitOutcome::Avoided);

	Rig.World.Advance(0.3f);
	TestEqual(TEXT("still slow at 0.3 real seconds"), WorldSettings->GetEffectiveTimeDilation(), 0.3f);
	Rig.World.Advance(0.2f);
	TestEqual(TEXT("normal speed after 0.4 real seconds"), WorldSettings->GetEffectiveTimeDilation(), 1.f);

	// An empty health bar opens the boss instead of killing it.
	Player->EndAction();
	for (int32 Hit = 0; Hit < 5; ++Hit)
	{
		Boss->ResolveIncomingHit(Rig.From(Player, 20.f));
	}
	TestFalse(TEXT("damage alone does not kill"), Boss->IsDead());
	TestTrue(TEXT("empty bar opens the boss"), Boss->IsPostureBroken());
	TestEqual(TEXT("no death event"), Deaths, 0);

	// Left alone, it gets back up.
	Rig.World.Advance(2.4f);
	TestFalse(TEXT("recovers if not deathblown"), Boss->IsPostureBroken());
	TestFalse(TEXT("still alive"), Boss->IsDead());

	// The last life.
	Boss->ResolveIncomingHit(Rig.From(Player, 20.f));
	TestTrue(TEXT("open again"), Boss->IsPostureBroken());
	Player->TryActivateOrBuffer(EActionInput::Attack);
	TestEqual(TEXT("no lives left"), Boss->GetLivesLeft(), 0);
	TestTrue(TEXT("dead"), Boss->IsDead());
	TestEqual(TEXT("one death event"), Deaths, 1);
	TestEqual(TEXT("no second phase event"), LivesLost, 1);
	TestNull(TEXT("a dead boss is not a target"), Player->FindDeathblowTarget());

	// A restart undoes all of it, slow motion included.
	Rig.Reset();
	TestEqual(TEXT("reset: lives"), Boss->GetLivesLeft(), 2);
	TestEqual(TEXT("reset: time dilation"), WorldSettings->GetEffectiveTimeDilation(), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTurnTakingTest, "Duel.Reactions.TurnTaking", ReactionTestFlags)
bool FTurnTakingTest::RunTest(const FString& Parameters)
{
	FReactionRig Rig;
	UCombatComponent* Boss = Rig.Boss;
	Rig.BossData->AutoDeflectAfterHits = 3;
	Rig.BossData->MaxHealth = 600.f;
	Rig.Reset();

	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		TestOutcome(*this, TEXT("first three hits land"), Boss->ResolveIncomingHit(Rig.From(Rig.Player)).Outcome, EHitOutcome::Hit);
	}
	const FHitResolution Fourth = Boss->ResolveIncomingHit(Rig.From(Rig.Player));
	TestOutcome(*this, TEXT("the fourth is deflected"), Fourth.Outcome, EHitOutcome::PerfectDeflect);
	TestTrue(TEXT("by rule, not by timing"), Fourth.bAutoDeflected);
	TestEqual(TEXT("the boss took three hits of damage"), Boss->GetHealth(), 540.f);
	TestEqual(TEXT("the attacker pays posture for being deflected"), Rig.Player->GetPosture(), 8.f);
	TestOutcome(*this, TEXT("the count starts over"), Boss->ResolveIncomingHit(Rig.From(Rig.Player)).Outcome, EHitOutcome::Hit);

	// Hits that are not in a row do not add up.
	Rig.Reset();
	Boss->ResolveIncomingHit(Rig.From(Rig.Player));
	Boss->ResolveIncomingHit(Rig.From(Rig.Player));
	Rig.World.Advance(2.5f);
	Boss->ResolveIncomingHit(Rig.From(Rig.Player));
	TestOutcome(*this, TEXT("a pause resets the streak"), Boss->ResolveIncomingHit(Rig.From(Rig.Player)).Outcome, EHitOutcome::Hit);

	// An open boss never deflects: that is the player's reward.
	Rig.Reset();
	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		Boss->ResolveIncomingHit(Rig.From(Rig.Player));
	}
	Boss->AddPosture(100.f, true);
	TestOutcome(*this, TEXT("no auto deflect while open"), Boss->ResolveIncomingHit(Rig.From(Rig.Player)).Outcome, EHitOutcome::Hit);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPostureRegenCurveTest, "Duel.Combat.PostureRegenByHealth", ReactionTestFlags)
bool FPostureRegenCurveTest::RunTest(const FString& Parameters)
{
	FReactionRig Rig;
	UCombatComponent* Boss = Rig.Boss;

	// Section 3: full speed above 75% health, 0.6 down to 50%, 0.3 below.
	UCurveFloat* Curve = NewObject<UCurveFloat>(Boss);
	Curve->FloatCurve.AddKey(0.f, 0.3f);
	Curve->FloatCurve.AddKey(0.5f, 0.3f);
	Curve->FloatCurve.AddKey(0.501f, 0.6f);
	Curve->FloatCurve.AddKey(0.75f, 0.6f);
	Curve->FloatCurve.AddKey(0.751f, 1.f);
	Curve->FloatCurve.AddKey(1.f, 1.f);
	Rig.BossData->RegenByHealthFraction = Curve;
	Rig.BossData->PostureRegenDelay = 0.f;
	Rig.BossData->PostureRegenPerSecond = 8.f;
	Rig.BossData->MaxHealth = 100.f;

	auto RegenOverOneSecondAt = [&Rig, Boss](int32 NumHitsTaken)
	{
		Rig.Reset();
		for (int32 Hit = 0; Hit < NumHitsTaken; ++Hit)
		{
			Boss->ResolveIncomingHit(Rig.From(Rig.Player, 10.f));
		}
		Boss->AddPosture(50.f, false);
		// Past the hitstop of the hits, so the whole second regenerates at full tick speed.
		Rig.World.Advance(0.2f);
		const float Start = Boss->GetPosture();
		Rig.World.Advance(1.f);
		return Start - Boss->GetPosture();
	};

	TestEqual(TEXT("90% health: 8 per second"), RegenOverOneSecondAt(1), 8.f, 0.3f);
	TestEqual(TEXT("60% health: 4.8 per second"), RegenOverOneSecondAt(4), 4.8f, 0.3f);
	TestEqual(TEXT("30% health: 2.4 per second"), RegenOverOneSecondAt(7), 2.4f, 0.3f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
