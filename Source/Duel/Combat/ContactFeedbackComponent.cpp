#include "Combat/ContactFeedbackComponent.h"
#include "CascadeFunctionLibrary.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelHitCameraShake.h"
#include "Combat/OutcomeFlash.h"
#include "Components/SkeletalMeshComponent.h"
#include "Game/DuelReactionComponent.h"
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
		float Gap = -1.f;
		const FVector Location = StageContact(Event, Gap);
		Present(Event, Location, Gap);
	}
	React(Event);
}

FVector UContactFeedbackComponent::StageContact(const FDeflectEvent& Event, float& OutGap) const
{
	OutGap = -1.f;
	UDuelReactionComponent* Attacker = Event.Attacker.IsValid() ? Event.Attacker->FindComponentByClass<UDuelReactionComponent>() : nullptr;
	UDuelReactionComponent* Defender = GetOwner()->FindComponentByClass<UDuelReactionComponent>();
	if (!Event.Moment.IsNone() || !Attacker)
	{
		return Event.ContactPoint;
	}
	// The hitstop that follows shows the blow where it landed, not where the frame ended.
	Attacker->HoldAtMontageTime(Event.AttackerMontageTime);

	const bool bBladeOnBlade = Event.Grade == EHitOutcome::PerfectDeflect || Event.Grade == EHitOutcome::LateDeflect || Event.Grade == EHitOutcome::Guard;
	FVector Base;
	FVector Tip;
	FVector Point = Event.ContactPoint;
	if (bBladeOnBlade && Defender && Attacker->GetBlade(Base, Tip))
	{
		// Steel on steel: the blades are brought together, and the sparks belong where they touch.
		Defender->MeetBlade(Base, Tip, Point, OutGap);
		if (OutGap > 2.f && Defender->GetBlade(Base, Tip))
		{
			// The defender's blade cannot reach: the trace reports a blow where it would touch
			// the body, past where a block stops it. So the attacker's blade is brought back
			// onto the block instead. Poses only: nobody's timing changes.
			Attacker->MeetBlade(Base, Tip, Point, OutGap);
		}
	}
	return Point;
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
	UDuelReactionComponent* Reaction = GetOwner()->FindComponentByClass<UDuelReactionComponent>();
	if (!Reaction || !Event.Moment.IsNone())
	{
		return;
	}
	const bool bAttacker = Event.Attacker == GetOwner();
	const bool bPerfect = Event.Grade == EHitOutcome::PerfectDeflect;
	const bool bDeflected = bPerfect || Event.Grade == EHitOutcome::LateDeflect;
	// Back the way the blade came; if the detector did not say, straight back from the defender.
	const FVector Back = !Event.AttackerTipVelocity.IsNearlyZero() ? -Event.AttackerTipVelocity.GetSafeNormal()
		: Event.Attacker.IsValid() && Event.Defender.IsValid() ? (Event.Attacker->GetActorLocation() - Event.Defender->GetActorLocation()).GetSafeNormal() : FVector::ZeroVector;

	if (bAttacker && bDeflected)
	{
		// Every deflect knocks the attacker's weapon back; the series goes on unless this was its last blow.
		Reaction->AddRecoil(Back, bPerfect ? 1.f : 0.6f);
		if (Event.bAutoDeflected || (bPerfect && Event.bLastOfSeries))
		{
			Reaction->PlayRepelled(0.5f);
		}
	}
	else if (bAttacker && Event.Grade == EHitOutcome::Guard && Event.bGuardBouncesBlade)
	{
		// A blow into the boss's block bounces off; into the player's plain block it does not (DECISIONS, D26).
		Reaction->AddRecoil(Back, 0.8f);
	}
	else if (!bAttacker && Event.bAutoDeflected)
	{
		// The boss deflecting by rule has to be seen doing it.
		Reaction->AddFlick(NextFlickSide, 1.4f);
		NextFlickSide = -NextFlickSide;
	}
	else if (!bAttacker && Event.Grade == EHitOutcome::Guard)
	{
		// A blocked blow pushes the guard in a little.
		Reaction->AddRecoil(-Back, 0.4f);
	}
	else if (!bAttacker && Event.Grade == EHitOutcome::Hit)
	{
		// A blow that lands is seen to land even when it does not stagger (super armor).
		Reaction->AddRecoil(-Back, 1.f);
	}
}
