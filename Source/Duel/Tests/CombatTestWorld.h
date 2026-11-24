#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatNotifies.h"
#include "Combat/WeaponTraceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

/**
 * A throwaway game world that the test steps by hand. The frame time is whatever the test
 * passes in, so "30 fps" and "144 fps" are exact and do not depend on the machine.
 */
struct FCombatTestWorld
{
	UWorld* World = nullptr;

	FCombatTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		// There is no game mode to start play, so begin play is dispatched by hand.
		World->GetWorldSettings()->NotifyBeginPlay();
	}

	~FCombatTestWorld()
	{
		World->EndPlay(EEndPlayReason::Quit);
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	double Now() const { return World->GetTimeSeconds(); }

	void Tick(float DeltaSeconds)
	{
		// Tick functions refuse to run twice in one engine frame.
		++GFrameCounter;
		World->Tick(LEVELTICK_All, DeltaSeconds);
	}

	void Advance(float Seconds, float Fps = 60.f)
	{
		const int32 NumFrames = FMath::RoundToInt(Seconds * Fps);
		for (int32 Frame = 0; Frame < NumFrames; ++Frame)
		{
			Tick(1.f / Fps);
		}
	}

	/** A bare actor with a combat component and the document's default player numbers. */
	UCombatComponent* SpawnFighter(const FVector& Location, float YawDegrees = 0.f, UClass* ActorClass = AActor::StaticClass())
	{
		AActor* Actor = World->SpawnActor<AActor>(ActorClass);
		// The root doubles as the hurtbox the weapon trace looks for.
		UCapsuleComponent* Root = NewObject<UCapsuleComponent>(Actor);
		Root->InitCapsuleSize(42.f, 96.f);
		Root->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Root->SetCollisionResponseToAllChannels(ECR_Ignore);
		Root->SetCollisionResponseToChannel(ECC_Weapon, ECR_Block);
		Actor->SetRootComponent(Root);
		Root->RegisterComponent();
		Actor->SetActorLocationAndRotation(Location, FRotator(0.f, YawDegrees, 0.f));

		UCombatComponent* Combat = NewObject<UCombatComponent>(Actor);
		Combat->RegisterComponent();
		return Combat;
	}
};

/**
 * The damage window marked on an action's montage, in real seconds from the start of the action.
 * Tests of the real assets read their timings from the markup instead of repeating numbers:
 * what they check is that the game does what the montage says.
 */
inline bool FindHitWindow(const UActionData* Action, float& OutStart, float& OutEnd)
{
	for (const FAnimNotifyEvent& Event : Action && Action->Montage ? Action->Montage->Notifies : TArray<FAnimNotifyEvent>())
	{
		if (Cast<UANS_HitWindow>(Event.NotifyStateClass))
		{
			OutStart = (Event.GetTriggerTime() - Action->MontageStartTime) / Action->PlayRate;
			OutEnd = (Event.GetEndTriggerTime() - Action->MontageStartTime) / Action->PlayRate;
			return true;
		}
	}
	return false;
}

inline FString OutcomeToString(EHitOutcome Outcome)
{
	return StaticEnum<EHitOutcome>()->GetNameStringByValue(static_cast<int64>(Outcome));
}

inline bool TestOutcome(FAutomationTestBase& Test, const TCHAR* What, EHitOutcome Actual, EHitOutcome Expected)
{
	return Test.TestEqual(What, OutcomeToString(Actual), OutcomeToString(Expected));
}

#endif // WITH_DEV_AUTOMATION_TESTS
