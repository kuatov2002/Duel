#include "Game/DuelPlayerCharacter.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Combat/WeaponTraceComponent.h"
#include "Duel.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelInputConfig.h"
#include "Game/DuelSettings.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Section 7: the camera looks down so the player sits in the lower third.
	constexpr float DefaultCameraPitch = -20.f;
	// Landing: the body arrives with its air speed while the landing clip plants both feet.
	// Most of the speed is dropped at touchdown and the stick is ignored for a moment, so the
	// feet do not slide under a planted pose.
	constexpr float LandingSpeedKept = 0.25f;
	constexpr float LandingLockSeconds = 0.2f;
}

ADuelPlayerCharacter::ADuelPlayerCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	// The capsule is the player's hurtbox (section 5).
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Weapon, ECR_Block);

	// No lock-on yet: the body follows the camera so the guard arc points where the player looks.
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = 450.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	// Braking has its own friction so stops can be tuned without touching how turns grip.
	GetCharacterMovement()->bUseSeparateBrakingFriction = true;
	GetCharacterMovement()->BrakingFriction = 10.f;

	// Standard mannequin placement inside the capsule.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Combat windows are driven by animation: it must tick even when the mesh is off screen or headless.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
	WeaponTrace = CreateDefaultSubobject<UWeaponTraceComponent>(TEXT("WeaponTrace"));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	// High and centred: the opponent's whole silhouette must clear the player's head.
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	CameraBoom->TargetArmLength = 600.f;
	CameraBoom->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

}

void ADuelPlayerCharacter::BeginPlay()
{
	if (!Combat->Data)
	{
		Combat->Data = UDuelSettings::Get().PlayerData.LoadSynchronous();
	}

	// Body and weapon from data, before components begin play.
	const UCombatantData& Data = Combat->GetData();
	if (Data.BodyMesh)
	{
		GetMesh()->SetSkeletalMesh(Data.BodyMesh);
		GetMesh()->SetAnimInstanceClass(Data.AnimClass);
	}
	// Windows are read from the montage position, so combat ticks after the mesh has advanced it.
	Combat->AddTickPrerequisiteComponent(GetMesh());
	WeaponTrace->SetMesh(GetMesh());
	WeaponTrace->BaseSocket = Data.WeaponBaseSocket;
	WeaponTrace->MidSocket = Data.WeaponMidSocket;
	WeaponTrace->TipSocket = Data.WeaponTipSocket;
	WeaponTrace->Radius = Data.WeaponTraceRadius;

	Super::BeginPlay();

	SpawnTransform = GetActorTransform();
	Combat->OnReset.AddUObject(this, &ADuelPlayerCharacter::HandleCombatReset);
	if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
	{
		GameMode->RegisterPlayer(Combat);
	}
}

void ADuelPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	Combat->PlayReaction(Combat->GetData().JumpStartMontage);
}

void ADuelPlayerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	Combat->PlayReaction(Combat->GetData().JumpLandMontage);
	GetCharacterMovement()->Velocity *= FVector(LandingSpeedKept, LandingSpeedKept, 1.f);
	LandingLockUntil = GetWorld()->GetTimeSeconds() + LandingLockSeconds;
}

void ADuelPlayerCharacter::HandleCombatReset()
{
	TeleportTo(SpawnTransform.GetLocation(), SpawnTransform.Rotator());
	if (AController* OwningController = GetController())
	{
		OwningController->SetControlRotation(FRotator(DefaultCameraPitch, SpawnTransform.Rotator().Yaw, 0.f));
	}
}

void ADuelPlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController)
	{
		PlayerController->SetControlRotation(FRotator(DefaultCameraPitch, GetActorRotation().Yaw, 0.f));
	}
	const UDuelInputConfig* Config = UDuelSettings::Get().InputConfig.LoadSynchronous();
	if (PlayerController && Config)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(Config->MappingContext, 0);
		}
	}
}

void ADuelPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	const UDuelInputConfig* Config = UDuelSettings::Get().InputConfig.LoadSynchronous();
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Config || !Input)
	{
		UE_LOG(LogDuel, Error, TEXT("Player input is not set up: check InputConfig in Project Settings > Duel."));
		return;
	}

	Input->BindAction(Config->MoveAction, ETriggerEvent::Triggered, this, &ADuelPlayerCharacter::Move);
	Input->BindAction(Config->MoveAction, ETriggerEvent::Completed, this, &ADuelPlayerCharacter::StopMoving);
	Input->BindAction(Config->LookAction, ETriggerEvent::Triggered, this, &ADuelPlayerCharacter::Look);
	Input->BindAction(Config->MouseLookAction, ETriggerEvent::Triggered, this, &ADuelPlayerCharacter::Look);

	// Started fires on the frame of the press. Every request goes through the same door,
	// TryActivateOrBuffer, so the buffer and the cancel rules apply to all of them alike.
	Input->BindAction(Config->GuardAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::Request, EActionInput::Guard);
	Input->BindAction(Config->AttackAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::Request, EActionInput::Attack);
	Input->BindAction(Config->DodgeAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::Request, EActionInput::Dodge);
	Input->BindAction(Config->JumpAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::Request, EActionInput::Jump);

	for (const ETriggerEvent Released : { ETriggerEvent::Completed, ETriggerEvent::Canceled })
	{
		Input->BindActionValueLambda(Config->GuardAction, Released, [this](const FInputActionValue&)
		{
			Combat->ReleaseInput(EActionInput::Guard);
		});
	}
}

void ADuelPlayerCharacter::Request(EActionInput Input)
{
	Combat->TryActivateOrBuffer(Input, Combat->GetMoveIntent());
}

void ADuelPlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	Combat->SetMoveIntent(Axis);
	if (Combat->IsActionActive())
	{
		// Attacks and steps move by root motion only: exact distance, predictable spacing.
		return;
	}
	if (GetWorld()->GetTimeSeconds() < LandingLockUntil)
	{
		return;
	}
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		// Walking away cuts the rest of the landing clip short: it is a full-body pose and
		// would slide. Does nothing when the clip is not playing.
		Anim->Montage_Stop(0.2f, Combat->GetData().JumpLandMontage);
	}
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void ADuelPlayerCharacter::StopMoving(const FInputActionValue& Value)
{
	Combat->SetMoveIntent(FVector2D::ZeroVector);
}

void ADuelPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}
