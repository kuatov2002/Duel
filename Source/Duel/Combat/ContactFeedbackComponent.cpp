#include "Combat/ContactFeedbackComponent.h"
#include "CascadeFunctionLibrary.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelHitCameraShake.h"
#include "Combat/OutcomeFlash.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/ActionData.h"
#include "Game/FeelCapture.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

void UContactFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>())
	{
		Combat->OnContact.AddUObject(this, &UContactFeedbackComponent::HandleContact);
	}
}

void UContactFeedbackComponent::HandleContact(const FDeflectEvent& Event)
{
	if (Event.Defender == GetOwner())
	{
		// Where the weapon touched, from the trace: on the blade, the body or the floor of a guard.
		Present(Event, Event.ContactPoint, -1.f);
	}
	React(Event);
}

void UContactFeedbackComponent::Present(const FDeflectEvent& Event, const FVector& Location, float Gap)
{
	const FOutcomeFeedback& Feedback = Event.Feedback;

	// All of this runs on world and real time, none of it on the frozen fighters' clocks.
	AOutcomeFlash::Spawn(GetWorld(), Location, Feedback.FlashColor, Feedback.FlashSize * DuelDebug::FlashScale());
	if (Feedback.Particles)
	{
		// Thrown towards the attacker, the way sparks leave a blade that was struck.
		UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, Feedback.Particles, Location, Event.Normal.Rotation(), FVector(Feedback.ParticleScale));
	}
	if (Feedback.Sparks)
	{
		// The pack's sparks are streams (a grinder, a welder). A clash is a stream cut short:
		// the emitter runs for a moment and what it threw flies on.
		if (UNiagaraComponent* Sparks = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Feedback.Sparks, Location, Event.Normal.Rotation(), FVector(Feedback.ParticleScale)))
		{
			FTimerHandle Handle;
			GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Sparks, [Sparks]() { Sparks->Deactivate(); }), FMath::Max(Feedback.SparkSeconds, 0.01f), false);
		}
	}
	if (Feedback.Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Feedback.Sound, Location, Feedback.Volume, Feedback.Pitch * FMath::FRandRange(0.95f, 1.05f));
	}
	if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		const float Shake = Feedback.ShakeScale * DuelDebug::ShakeScale();
		if (Shake > 0.f)
		{
			Controller->ClientStartCameraShake(UDuelHitCameraShake::StaticClass(), Shake);
		}
		if (Feedback.Rumble > 0.f)
		{
			Controller->PlayDynamicForceFeedback(Feedback.Rumble, Feedback.RumbleSeconds, true, true, true, true);
		}
	}

	if (AFeelCapture* Capture = AFeelCapture::Get(GetWorld()))
	{
		Capture->AddEvent(TEXT("spark"), FString::Printf(TEXT("%s at=%.1f;%.1f;%.1f blade_gap=%.1f sound=%s"),
			Event.Moment.IsNone() ? *StaticEnum<EHitOutcome>()->GetNameStringByValue(static_cast<int64>(Event.Grade)) : *Event.Moment.ToString(),
			Location.X, Location.Y, Location.Z, Gap, *GetNameSafe(Feedback.Sound)));
	}
}

void UContactFeedbackComponent::React(const FDeflectEvent& Event)
{
	// Every reaction is a clip of this fighter's own pack (DECISIONS, D47). The defender's clips
	// (deflect, hit on the guard, flinch, posture break) are started by the combat component as it
	// resolves the blow; what is left here is the attacker thrown back when its blow is deflected.
	UCombatComponent* Combat = GetOwner()->FindComponentByClass<UCombatComponent>();
	if (!Combat || !Event.Moment.IsNone() || Event.Attacker != GetOwner())
	{
		return;
	}
	const bool bPerfect = Event.Grade == EHitOutcome::PerfectDeflect;
	const bool bDeflected = bPerfect || Event.Grade == EHitOutcome::LateDeflect;
	// The last blow of a series deflected, or any blow the defender turned away by rule, ends the
	// attacker's turn (REFERENCE_SPEC, C and E). Blows in the middle of a series go on.
	if (bDeflected && (Event.bAutoDeflected || (Event.bLastOfSeries && !Combat->bSeriesGoesOn)) && !Combat->IsDead() && !Combat->IsPostureBroken())
	{
		if (const UActionData* Repelled = Combat->GetData().RepelledAction)
		{
			Combat->StartAction(Repelled);
		}
	}
}
