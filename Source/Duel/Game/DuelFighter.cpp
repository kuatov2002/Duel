#include "Game/DuelFighter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AnimNotifyState_MotionWarping.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatNotifies.h"
#include "Combat/CombatantData.h"
#include "Combat/ContactFeedbackComponent.h"
#include "Combat/WeaponTraceComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Duel.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "MotionWarpingComponent.h"
#include "TimerManager.h"

namespace
{
	const FName AttackWarpTarget(TEXT("AttackTarget"));
	// REFERENCE_SPEC, H: the attacker stops this far from the target's capsule, and the warp
	// adds at most this much to what the clip travels by itself.
	constexpr float AttackStopDistance = 100.f;
	constexpr float AttackMaxExtraTravel = 200.f;
}

ADuelFighter::ADuelFighter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Two capsules (DECISIONS, D51). The root one keeps bodies apart: the packs' stances are wide and
	// a body inside the other's reads as a bug. The hurtbox (section 5) is the body's real width,
	// and only blades see it.
	GetCapsuleComponent()->InitCapsuleSize(PushRadius, 96.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Weapon, ECR_Ignore);
	Hurtbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Hurtbox"));
	Hurtbox->SetupAttachment(GetCapsuleComponent());
	Hurtbox->InitCapsuleSize(42.f, 96.f);
	Hurtbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Hurtbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	Hurtbox->SetCollisionResponseToChannel(ECC_Weapon, ECR_Block);

	// Standard mannequin placement inside the capsule.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Combat windows are driven by animation: it must tick even when the mesh is off screen or headless.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
	WeaponTrace = CreateDefaultSubobject<UWeaponTraceComponent>(TEXT("WeaponTrace"));

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(GetMesh());
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
	ContactFeedback = CreateDefaultSubobject<UContactFeedbackComponent>(TEXT("ContactFeedback"));
}

void ADuelFighter::BeginPlay()
{
	if (!Combat->Data)
	{
		Combat->Data = LoadDefaultData();
	}

	// Body and weapon from data, before components begin play.
	const UCombatantData& Data = Combat->GetData();
	if (Data.BodyMesh)
	{
		GetMesh()->SetSkeletalMesh(Data.BodyMesh);
		GetMesh()->SetAnimInstanceClass(Data.AnimClass);
	}
	for (int32 Index = 0; Index < Data.BodyMaterials.Num(); ++Index)
	{
		GetMesh()->SetMaterial(Index, Data.BodyMaterials[Index]);
	}
	// The whole actor is scaled, capsule and sockets included, so reach grows with the body.
	SetActorScale3D(FVector(Data.BodyScale));
	if (Data.WeaponMesh)
	{
		WeaponMesh->SetStaticMesh(Data.WeaponMesh);
		WeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Data.WeaponSocket);
		WeaponMesh->SetRelativeScale3D(FVector(Data.WeaponScale));
	}

	// Windows are read from the montage position, so combat ticks after the mesh has advanced it.
	Combat->AddTickPrerequisiteComponent(GetMesh());
	WeaponTrace->SetMesh(GetMesh());
	WeaponTrace->BaseSocket = Data.WeaponBaseSocket;
	WeaponTrace->MidSocket = Data.WeaponMidSocket;
	WeaponTrace->TipSocket = Data.WeaponTipSocket;
	WeaponTrace->Radius = Data.WeaponTraceRadius;

	Super::BeginPlay();

	Combat->OnActionStarted.AddUObject(this, &ADuelFighter::AimAttack);
	// Dying and losing a life are not actions: they end everything and lock nothing. A deathblow's
	// victim falls when the blade reaches it, not when the executioner starts to move.
	Combat->OnContact.AddWeakLambda(this, [this](const FDeflectEvent& Event)
	{
		if (Event.Moment != TEXT("Deathblow") || Event.Defender != this)
		{
			return;
		}
		const ADuelFighter* By = Cast<ADuelFighter>(Event.Attacker.Get());
		const UActionData* Blow = By ? By->GetCombat()->GetData().DeathblowAction.Get() : nullptr;
		const float Delay = Blow ? Blow->ImpactTime / FMath::Max(Blow->PlayRate, 0.01f) : 0.f;
		bDeathblowReactionPending = true;
		GetWorldTimerManager().SetTimer(DeathblowTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			bDeathblowReactionPending = false;
			PlayBodyMontage(Combat->IsDead() ? Combat->GetData().DeathMontage : Combat->GetData().LifeLostMontage);
		}), FMath::Max(Delay, 0.01f), false);
	});
	Combat->OnDied.AddWeakLambda(this, [this]()
	{
		if (!bDeathblowReactionPending)
		{
			PlayBodyMontage(Combat->GetData().DeathMontage);
		}
	});
	Combat->OnReset.AddWeakLambda(this, [this]()
	{
		bDeathblowReactionPending = false;
		GetWorldTimerManager().ClearTimer(DeathblowTimer);
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			Anim->StopAllMontages(0.f);
		}
	});
}

void ADuelFighter::PlayBodyMontage(UAnimMontage* Montage)
{
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (Anim && Montage)
	{
		Anim->StopAllMontages(0.1f);
		Anim->Montage_Play(Montage);
	}
}

void ADuelFighter::TurnTowards(const FVector& Direction, float DegreesPerSecond, float DeltaTime)
{
	if (DegreesPerSecond > 0.f && !Direction.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, Direction.Rotation().Yaw, 0.f), DeltaTime, DegreesPerSecond));
	}
}

void ADuelFighter::AimAttack(const UActionData* Action)
{
	MotionWarping->RemoveWarpTarget(AttackWarpTarget);

	// The montage says where the warp may act (the wind-up) and when the blade arrives.
	const UAnimMontage* Montage = Action ? Action->Montage.Get() : nullptr;
	float WarpEnd = -1.f;
	float HitStart = -1.f;
	for (const FAnimNotifyEvent& Event : Montage ? Montage->Notifies : TArray<FAnimNotifyEvent>())
	{
		if (Cast<UAnimNotifyState_MotionWarping>(Event.NotifyStateClass))
		{
			WarpEnd = Event.GetEndTriggerTime();
		}
		else if (Cast<UANS_HitWindow>(Event.NotifyStateClass) && HitStart < 0.f)
		{
			HitStart = Event.GetTriggerTime();
		}
	}
	const AActor* Target = GetAttackTarget();
	if (!Target || WarpEnd < 0.f || HitStart < 0.f)
	{
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FVector Direction = ToTarget.GetSafeNormal2D();
	// What the clip still travels between the end of the warp and the hit: the warp has to
	// leave room for it, or the strike would end inside the target.
	const auto Travel = [this, Montage, &Direction](float From, float To)
	{
		const FTransform World = GetMesh()->ConvertLocalRootMotionToWorld(Montage->ExtractRootMotionFromTrackRange(From, To, FAnimExtractContext()));
		return static_cast<float>(FVector::DotProduct(World.GetTranslation(), Direction));
	};
	// A bigger body has a longer reach and stops further away.
	const float Wanted = ToTarget.Size2D() - Target->GetSimpleCollisionRadius() - AttackStopDistance * GetActorScale3D().X - Travel(WarpEnd, HitStart);
	const float Closing = FMath::Clamp(Wanted, 0.f, Travel(0.f, WarpEnd) + AttackMaxExtraTravel);
	MotionWarping->AddOrUpdateWarpTargetFromLocation(AttackWarpTarget, GetActorLocation() + Direction * Closing);
}

void ADuelFighter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Actions travel as authored; locomotion as far as the feet step (FFighterAnimSet::LocomotionTravelScale).
	SetAnimRootMotionTranslationScale(Combat->IsActionActive() ? 1.f : Combat->GetData().AnimSet.LocomotionTravelScale);
}

void ADuelFighter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	GetCharacterMovement()->Velocity *= FVector(0.f, 0.f, 1.f);
}
