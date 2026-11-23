#include "Game/DuelPlayerCharacter.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Duel.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelInputConfig.h"
#include "Game/DuelSettings.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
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
	// Section 7: the camera looks down 10 to 15 degrees so the player sits in the lower third.
	constexpr float DefaultCameraPitch = -20.f;
}

ADuelPlayerCharacter::ADuelPlayerCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// Greybox has no lock-on yet: the body follows the camera so the guard arc points where the player looks.
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->MaxWalkSpeed = 450.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;

	Combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	// High and centred: the opponent's whole silhouette must clear the player's head.
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	CameraBoom->TargetArmLength = 600.f;
	CameraBoom->bUsePawnControlRotation = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	// Placeholder visuals from engine content; replaced by the skeletal mesh at the character stage.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(RootComponent);
	BodyMesh->SetStaticMesh(Cylinder.Object);
	BodyMesh->SetMaterial(0, ShapeMaterial.Object);
	BodyMesh->SetRelativeScale3D(FVector(0.5f, 0.5f, 1.9f));
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	NoseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NoseMesh"));
	NoseMesh->SetupAttachment(RootComponent);
	NoseMesh->SetStaticMesh(Cube.Object);
	NoseMesh->SetMaterial(0, ShapeMaterial.Object);
	NoseMesh->SetRelativeLocation(FVector(35.f, 0.f, 50.f));
	NoseMesh->SetRelativeScale3D(FVector(0.4f, 0.15f, 0.15f));
	NoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADuelPlayerCharacter::BeginPlay()
{
	if (!Combat->Data)
	{
		Combat->Data = UDuelSettings::Get().PlayerData.LoadSynchronous();
	}
	Super::BeginPlay();

	// Light fighter on dark ground (section 10).
	for (UStaticMeshComponent* Part : { BodyMesh.Get(), NoseMesh.Get() })
	{
		Part->CreateAndSetMaterialInstanceDynamic(0)->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.85f, 0.8f));
	}

	SpawnTransform = GetActorTransform();
	Combat->OnReset.AddUObject(this, &ADuelPlayerCharacter::HandleCombatReset);
	Combat->OnDied.AddWeakLambda(this, [this]()
	{
		if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
		{
			GameMode->NotifyPlayerDied();
		}
	});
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
	Input->BindAction(Config->LookAction, ETriggerEvent::Triggered, this, &ADuelPlayerCharacter::Look);
	Input->BindAction(Config->MouseLookAction, ETriggerEvent::Triggered, this, &ADuelPlayerCharacter::Look);

	// Started fires on the frame of the press: the deflect window opens with no startup.
	Input->BindAction(Config->GuardAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::GuardPressed);
	Input->BindAction(Config->GuardAction, ETriggerEvent::Completed, this, &ADuelPlayerCharacter::GuardReleased);
	Input->BindAction(Config->GuardAction, ETriggerEvent::Canceled, this, &ADuelPlayerCharacter::GuardReleased);
}

void ADuelPlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void ADuelPlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ADuelPlayerCharacter::GuardPressed()
{
	Combat->PressGuard();
}

void ADuelPlayerCharacter::GuardReleased()
{
	Combat->ReleaseGuard();
}
