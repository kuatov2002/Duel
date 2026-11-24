#include "Tests/CombatTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/ActionData.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	constexpr EAutomationTestFlags ActionTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/**
	 * A fighter with a three-hit combo and a dodge, none of which has a montage. Without a
	 * montage nothing opens windows by itself, so the test opens and closes them by hand and
	 * checks the rules in isolation from any animation asset.
	 */
	struct FActionRig
	{
		FCombatTestWorld World;
		UCombatComponent* Combat;
		UCombatantData* Data;
		UActionData* Attack1;
		UActionData* Attack2;
		UActionData* Attack3;
		UActionData* Dodge;

		FActionRig()
		{
			World.Advance(1.f);
			Combat = World.SpawnFighter(FVector::ZeroVector);

			Attack1 = NewObject<UActionData>(Combat, TEXT("Attack1"));
			Attack2 = NewObject<UActionData>(Combat, TEXT("Attack2"));
			Attack3 = NewObject<UActionData>(Combat, TEXT("Attack3"));
			Dodge = NewObject<UActionData>(Combat, TEXT("Dodge"));
			Attack1->ComboNext = Attack2;
			Attack2->ComboNext = Attack3;
			Attack1->StateTag = Attack2->StateTag = Attack3->StateTag = DuelTags::State_Attacking;
			Dodge->StateTag = DuelTags::State_Dodging;

			Data = NewObject<UCombatantData>(Combat);
			Data->Actions.Add(EActionInput::Attack, Attack1);
			Data->Actions.Add(EActionInput::Dodge, Dodge);
			Combat->Data = Data;
		}

		void Neutral()
		{
			Combat->ReleaseInput(EActionInput::Guard);
			Combat->ResetCombatState();
		}

		/** Fresh attack with exactly these windows open. */
		void AttackWith(std::initializer_list<FGameplayTag> Windows)
		{
			Neutral();
			Combat->TryActivateOrBuffer(EActionInput::Attack);
			for (const FGameplayTag& Window : Windows)
			{
				Combat->OpenWindow(Window);
			}
		}

		const TCHAR* Current() const
		{
			const UActionData* Action = Combat->GetCurrentAction();
			return Action == Attack1 ? TEXT("Attack1") : Action == Attack2 ? TEXT("Attack2") : Action == Attack3 ? TEXT("Attack3") : Action == Dodge ? TEXT("Dodge") : TEXT("none");
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCancelTableTest, "Duel.Actions.CancelTable", ActionTestFlags)
bool FCancelTableTest::RunTest(const FString& Parameters)
{
	FActionRig Rig;
	UCombatComponent* Combat = Rig.Combat;

	// Neutral: everything starts.
	Rig.Neutral();
	TestTrue(TEXT("neutral: attack starts"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("neutral: attack is current"), Rig.Current(), TEXT("Attack1"));
	TestTrue(TEXT("attack holds its state tag"), Combat->StateTags.HasTagExact(DuelTags::State_Attacking));

	// Attack, startup: guard and dodge cancel at once; nothing else.
	const auto Startup = { DuelTags::Window_Cancel_Guard.GetTag(), DuelTags::Window_Cancel_Dodge.GetTag() };
	Rig.AttackWith(Startup);
	TestTrue(TEXT("startup: guard cancels"), Combat->TryActivateOrBuffer(EActionInput::Guard));
	TestTrue(TEXT("startup: guard is up"), Combat->IsGuardHeld());
	TestFalse(TEXT("startup: the attack is gone"), Combat->IsActionActive());
	TestFalse(TEXT("startup: its state tag is gone"), Combat->StateTags.HasTagExact(DuelTags::State_Attacking));

	Rig.AttackWith(Startup);
	TestTrue(TEXT("startup: dodge cancels"), Combat->TryActivateOrBuffer(EActionInput::Dodge));
	TestEqual(TEXT("startup: dodge is current"), Rig.Current(), TEXT("Dodge"));

	Rig.AttackWith(Startup);
	TestFalse(TEXT("startup: no jump"), Combat->TryActivateOrBuffer(EActionInput::Jump));
	TestFalse(TEXT("startup: no heal"), Combat->TryActivateOrBuffer(EActionInput::Heal));
	TestFalse(TEXT("startup: no second attack"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("startup: still the first attack"), Rig.Current(), TEXT("Attack1"));
	TestEqual(TEXT("startup: nothing queued without a buffer window"), Combat->GetNumBufferedInputs(), 0);

	// Attack, active frames: nothing cancels.
	Rig.AttackWith({});
	for (const EActionInput Input : { EActionInput::Attack, EActionInput::Guard, EActionInput::Dodge, EActionInput::Jump, EActionInput::Heal })
	{
		TestFalse(TEXT("active: nothing cancels"), Combat->TryActivateOrBuffer(Input));
	}
	TestEqual(TEXT("active: still the first attack"), Rig.Current(), TEXT("Attack1"));
	TestFalse(TEXT("active: no guard"), Combat->IsGuardHeld());

	// Attack, recovery: attack is buffered and chains in the combo window; guard and dodge cancel.
	const auto Recovery = { DuelTags::Window_BufferOpen.GetTag(), DuelTags::Window_Cancel_Guard.GetTag(), DuelTags::Window_Cancel_Dodge.GetTag(), DuelTags::Window_Cancel_Jump.GetTag() };
	Rig.AttackWith(Recovery);
	TestFalse(TEXT("recovery: attack does not start at once"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("recovery: attack is queued"), Combat->GetNumBufferedInputs(), 1);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("recovery: the combo window runs the queued attack"), Rig.Current(), TEXT("Attack2"));
	TestEqual(TEXT("recovery: the queue is empty afterwards"), Combat->GetNumBufferedInputs(), 0);
	TestFalse(TEXT("the new attack starts with no windows"), Combat->StateTags.HasTagExact(DuelTags::Window_Combo));

	Rig.AttackWith(Recovery);
	TestTrue(TEXT("recovery: guard cancels"), Combat->TryActivateOrBuffer(EActionInput::Guard));
	Rig.AttackWith(Recovery);
	TestTrue(TEXT("recovery: dodge cancels"), Combat->TryActivateOrBuffer(EActionInput::Dodge));
	Rig.AttackWith(Recovery);
	TestFalse(TEXT("recovery: heal only after its own window"), Combat->TryActivateOrBuffer(EActionInput::Heal));

	// A live press inside the combo window chains at once, and the chain runs 1 -> 2 -> 3.
	Rig.AttackWith({ DuelTags::Window_Combo.GetTag() });
	TestTrue(TEXT("combo window: second attack"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("second attack is current"), Rig.Current(), TEXT("Attack2"));
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestTrue(TEXT("combo window: third attack"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("third attack is current"), Rig.Current(), TEXT("Attack3"));

	// Dodge row: each follow-up waits for its own window.
	Rig.Neutral();
	Combat->TryActivateOrBuffer(EActionInput::Dodge);
	TestFalse(TEXT("dodge: no early attack"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestFalse(TEXT("dodge: no early guard"), Combat->TryActivateOrBuffer(EActionInput::Guard));
	Combat->ReleaseInput(EActionInput::Guard);
	Combat->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestFalse(TEXT("dodge: the early guard press was kept and ran when its window opened"), Combat->IsActionActive());

	Rig.Neutral();
	Combat->TryActivateOrBuffer(EActionInput::Dodge);
	Combat->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestFalse(TEXT("dodge: the guard window does not let an attack through"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestTrue(TEXT("dodge: guard after its window"), Combat->TryActivateOrBuffer(EActionInput::Guard));
	TestFalse(TEXT("dodge: cancelled by the guard"), Combat->IsActionActive());

	Rig.Neutral();
	Combat->TryActivateOrBuffer(EActionInput::Dodge);
	Combat->OpenWindow(DuelTags::Window_Cancel_Attack);
	TestTrue(TEXT("dodge: attack after its window"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("dodge: into the first attack"), Rig.Current(), TEXT("Attack1"));

	// Defence is never dropped (DECISIONS, D21). A guard press on frames that cannot be cancelled,
	// with no buffer window open, waits for the first frame that can be, and wipes queued attacks.
	FAttackData Hit;
	Rig.AttackWith({ DuelTags::Window_BufferOpen.GetTag() });
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Rig.AttackWith({});
	Combat->TryActivateOrBuffer(EActionInput::Guard);
	TestFalse(TEXT("active: the guard waits"), Combat->IsGuardHeld());
	TestEqual(TEXT("active: the guard press is kept without a buffer window"), Combat->GetNumBufferedInputs(), 1);
	Combat->OpenWindow(DuelTags::Window_BufferOpen);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Combat->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestTrue(TEXT("first cancellable frame: the guard is up"), Combat->IsGuardHeld());
	TestFalse(TEXT("the attack was cancelled"), Combat->IsActionActive());
	TestEqual(TEXT("and the queued attack is gone"), Combat->GetNumBufferedInputs(), 0);
	TestOutcome(*this, TEXT("a kept press deflects from the moment it runs"), Combat->ResolveIncomingHit(Hit).Outcome, EHitOutcome::PerfectDeflect);

	// Holding is a state. A press too old for the buffer, with the button still down, raises a
	// plain guard the moment the action can be left.
	Rig.AttackWith({});
	Combat->TryActivateOrBuffer(EActionInput::Guard);
	Rig.World.Advance(0.5f);
	Combat->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestTrue(TEXT("held guard comes up when the action becomes cancellable"), Combat->IsGuardHeld());
	TestFalse(TEXT("and cancels it"), Combat->IsActionActive());
	TestOutcome(*this, TEXT("that guard is a plain guard"), Combat->ResolveIncomingHit(Hit).Outcome, EHitOutcome::Guard);

	// The same at the end of an action that never opened a window.
	Rig.AttackWith({});
	Combat->TryActivateOrBuffer(EActionInput::Guard);
	Rig.World.Advance(0.5f);
	Combat->EndAction();
	TestTrue(TEXT("held guard comes up when the action ends"), Combat->IsGuardHeld());

	// A button already down when the action began does not cut the action short.
	Rig.Neutral();
	Combat->TryActivateOrBuffer(EActionInput::Guard);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Combat->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestTrue(TEXT("attacking out of a held guard: the attack is not cancelled by the hold"), Combat->IsActionActive());
	Combat->EndAction();
	TestTrue(TEXT("and the guard returns when it ends"), Combat->IsGuardHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputBufferTest, "Duel.Actions.InputBuffer", ActionTestFlags)
bool FInputBufferTest::RunTest(const FString& Parameters)
{
	FActionRig Rig;
	UCombatComponent* Combat = Rig.Combat;
	AWorldSettings* WorldSettings = Rig.World.World->GetWorldSettings();
	const auto Buffering = { DuelTags::Window_BufferOpen.GetTag() };

	// 0.3 s old: still good.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Rig.World.Advance(0.3f);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("a 0.3 s old press runs"), Rig.Current(), TEXT("Attack2"));

	// 0.45 s old: dropped.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Rig.World.Advance(0.45f);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("a 0.45 s old press is dropped"), Rig.Current(), TEXT("Attack1"));

	// Slow motion stretches game time, not the player's patience: 0.45 real seconds is still too old
	// even though only 0.045 game seconds went by.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	WorldSettings->SetTimeDilation(0.1f);
	const double GameTimeBefore = Rig.World.Now();
	Rig.World.Advance(0.45f);
	TestTrue(TEXT("slow motion: little game time passed"), Rig.World.Now() - GameTimeBefore < 0.06);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("slow motion: the press aged in real time"), Rig.Current(), TEXT("Attack1"));

	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Rig.World.Advance(0.3f);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("slow motion: a 0.3 s old press runs"), Rig.Current(), TEXT("Attack2"));
	WorldSettings->SetTimeDilation(1.f);

	// Hitstop freezes the fighter, not the buffer: a press made during it is kept, and it ages.
	Rig.AttackWith(Buffering);
	Combat->ApplyHitstop(0.2f);
	TestFalse(TEXT("hitstop: the press cannot act yet"), Combat->TryActivateOrBuffer(EActionInput::Attack));
	TestEqual(TEXT("hitstop: the press is queued"), Combat->GetNumBufferedInputs(), 1);
	Rig.World.Advance(0.3f);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("hitstop: the queued press runs afterwards"), Rig.Current(), TEXT("Attack2"));

	Rig.AttackWith(Buffering);
	Combat->ApplyHitstop(0.2f);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Rig.World.Advance(0.45f);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("hitstop: an old press is still dropped"), Rig.Current(), TEXT("Attack1"));

	// Oldest first, one action per window, the rest discarded.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Dodge);
	Rig.World.Advance(0.05f);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	TestEqual(TEXT("three presses queued"), Combat->GetNumBufferedInputs(), 3);
	Combat->OpenWindow(DuelTags::Window_Cancel_Dodge);
	TestEqual(TEXT("the oldest press wins"), Rig.Current(), TEXT("Dodge"));
	TestEqual(TEXT("the rest is discarded"), Combat->GetNumBufferedInputs(), 0);

	// A window that does not fit the oldest press runs the oldest one it does fit.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Dodge);
	Combat->TryActivateOrBuffer(EActionInput::Attack);
	Combat->OpenWindow(DuelTags::Window_Combo);
	TestEqual(TEXT("the combo window skips the queued dodge"), Rig.Current(), TEXT("Attack2"));

	// A queued tap of guard still deflects when it runs, although the button is already up.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Guard);
	Combat->ReleaseInput(EActionInput::Guard);
	Rig.World.Advance(0.1f);
	Combat->OpenWindow(DuelTags::Window_Cancel_Guard);
	TestFalse(TEXT("queued guard tap: attack cancelled"), Combat->IsActionActive());
	TestTrue(TEXT("queued guard tap: the tap's short guard is up"), Combat->IsGuardHeld());
	FAttackData Hit;
	Hit.HitTime = Rig.World.Now() + 0.05;
	TestOutcome(*this, TEXT("queued guard tap deflects from the moment it runs"), Combat->ResolveIncomingHit(Hit).Outcome, EHitOutcome::PerfectDeflect);

	// A press at the end of an action with no window left runs when the action ends.
	Rig.AttackWith(Buffering);
	Combat->TryActivateOrBuffer(EActionInput::Dodge);
	Combat->EndAction();
	TestEqual(TEXT("a queued press runs when the action ends"), Rig.Current(), TEXT("Dodge"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeDirectionTest, "Duel.Actions.DodgeDirection", ActionTestFlags)
bool FDodgeDirectionTest::RunTest(const FString& Parameters)
{
	FActionRig Rig;
	UCombatComponent* Combat = Rig.Combat;
	const FVector2D Left(-1.f, 0.f);
	const FVector2D Back(0.f, -1.f);

	// Queued with the stick left; by the time it runs the stick points back: it goes back.
	Rig.AttackWith({ DuelTags::Window_BufferOpen.GetTag() });
	Combat->SetMoveIntent(Left);
	Combat->TryActivateOrBuffer(EActionInput::Dodge, Left);
	Combat->SetMoveIntent(Back);
	Combat->OpenWindow(DuelTags::Window_Cancel_Dodge);
	TestEqual(TEXT("stick tilted at execution wins"), Combat->GetActionDirection(), Back);

	// Stick released (or barely tilted) by then: the direction of the press is kept.
	Rig.AttackWith({ DuelTags::Window_BufferOpen.GetTag() });
	Combat->SetMoveIntent(Left);
	Combat->TryActivateOrBuffer(EActionInput::Dodge, Left);
	Combat->SetMoveIntent(FVector2D(0.f, -0.4f));
	Combat->OpenWindow(DuelTags::Window_Cancel_Dodge);
	TestEqual(TEXT("stick below the threshold keeps the stored direction"), Combat->GetActionDirection(), Left);
	Combat->SetMoveIntent(FVector2D::ZeroVector);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
