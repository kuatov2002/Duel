#include "Game/DuelPlayerCharacter.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Combat/WeaponTraceComponent.h"
#include "Duel.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelInputConfig.h"
#include "Game/DuelSettings.h"
#include "Bot/PlayerBotController.h"
#include "Game/LockOnComponent.h"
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
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Section 7: the camera looks down so the player sits in the lower third.
	constexpr float DefaultCameraPitch = -11.f;
	// Landing: the body arrives with its air speed while the landing clip plants both feet.
	// Most of the speed is dropped at touchdown and the stick is ignored for a moment, so the
	// feet do not slide under a planted pose.
	constexpr float LandingSpeedKept = 0.25f;
	constexpr float LandingLockSeconds = 0.2f;

	// Section 2.1: run, and strafe while locked on; turn rates out of and in lock-on.
	// Both are the speeds the locomotion clips were authored for (jog 600, walk 300), so each
	// plays alone and the feet hold; at the document's 450 the run was a blend of the two and
	// slid by 15% (TUNING_LOG, T5).
	constexpr float RunSpeed = 600.f;
	constexpr float StrafeSpeed = 300.f;
	// Walking behind a raised guard: slower than a strafe, the price of being covered.
	constexpr float GuardWalkSpeed = 200.f;
	// REFERENCE_SPEC, H: a turn on the spot takes no more than 0.2 s, so 180 degrees need 900 a second.
	constexpr float FreeTurnRate = 900.f;
	// REFERENCE_SPEC, H: up to running speed in 0.15-0.25 s, to a stop in 0.10-0.15 s.
	constexpr float SecondsToRun = 0.2f;
	constexpr float SecondsToStop = 0.125f;
	// Soft auto-target without lock-on: a cone of 60 degrees, 4 m deep.
	constexpr float SoftTargetRange = 400.f;
	constexpr float SoftTargetHalfAngle = 30.f;
	constexpr float LockedTurnRate = 540.f;

	// Section 7, camera. Below SqueezedArm the camera is being pushed in by a wall: it climbs,
	// and once it is nearly inside the body the body stops being drawn.
	constexpr float SqueezedArm = 120.f;
	constexpr float HideBodyArm = 60.f;
	constexpr float SqueezePitch = 20.f;
	// A big enemy closer than this fills the frame: look further down and widen the view.
	constexpr float CloseEnemyDistance = 300.f;
	constexpr float CloseEnemyPitch = 8.f;
	constexpr float CloseEnemyFieldOfView = 5.f;
	constexpr float FieldOfViewInterpSpeed = 6.f;
}

ADuelPlayerCharacter::ADuelPlayerCharacter()
{
	// Free: the body turns to where it walks. Locked on: it turns to the target (see Tick).
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, FreeTurnRate, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
	GetCharacterMovement()->MaxAcceleration = RunSpeed / SecondsToRun;
	// A stop is a straight ramp of known length: friction off for braking, deceleration only.
	GetCharacterMovement()->bUseSeparateBrakingFriction = true;
	GetCharacterMovement()->BrakingFriction = 0.f;
	GetCharacterMovement()->BrakingDecelerationWalking = RunSpeed / SecondsToStop;

	LockOn = CreateDefaultSubobject<ULockOnComponent>(TEXT("LockOn"));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	// REFERENCE_SPEC, G: the camera looks at a point 150 cm above the player's feet (the capsule's
	// centre is at 96) from 450 cm away, with a 70 degree field of view.
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 54.f));
	CameraBoom->TargetArmLength = 450.f;
	// Shifted right, so the player stands left of the centre and the opponent is not behind him.
	CameraBoom->SocketOffset = FVector(0.f, 45.f, 0.f);
	CameraBoom->bUsePawnControlRotation = true;
	// Section 7: a probe of 12 to 20 cm keeps the camera out of walls, lag takes the jitter out.
	CameraBoom->ProbeSize = 16.f;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 11.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 9.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(70.f);
	// No motion blur: the frame of a contact is a pose that was just put there, and blur would
	// smear exactly the frame that has to be read.
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;

}

UCombatantData* ADuelPlayerCharacter::LoadDefaultData() const
{
	return UDuelSettings::Get().PlayerData.LoadSynchronous();
}

void ADuelPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	SpawnTransform = GetActorTransform();
	BaseFieldOfView = Camera->FieldOfView;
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

void ADuelPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const AActor* Target = LockOn->GetTarget();
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	// Guarding strafes like lock-on does: the body keeps facing the way the camera looks while
	// the legs play the directional locomotion under the guard's upper-body pose.
	const bool bGuarding = Combat->IsGuardHeld();
	const bool bStrafe = Target || bGuarding;
	// During an action the body turns only as far as the action's tracking windows allow
	// (REFERENCE_SPEC, H): freely in the wind-up, slowly up to the end of the damage window,
	// not at all in the recovery. The movement component keeps its hands off meanwhile.
	const bool bActing = Combat->IsActionActive();
	Movement->bOrientRotationToMovement = !bStrafe && !bActing;
	// Locked on, the body faces the target itself: the camera looks past it to one side
	// (ULockOnComponent::YawOffset), and the guard arc must be centred on the opponent.
	Movement->bUseControllerDesiredRotation = bStrafe && !Target && !bActing;
	if (bActing)
	{
		const AActor* Aim = GetAttackTarget();
		TurnTowards(Aim ? Aim->GetActorLocation() - GetActorLocation() : MoveWorld, Combat->GetTrackingRate(), DeltaTime);
	}
	else if (Target)
	{
		TurnTowards(Target->GetActorLocation() - GetActorLocation(), LockedTurnRate, DeltaTime);
	}
	Movement->RotationRate.Yaw = bStrafe ? LockedTurnRate : FreeTurnRate;
	Movement->MaxWalkSpeed = bGuarding ? GuardWalkSpeed : Target ? StrafeSpeed : RunSpeed;

	const float Arm = FVector::Dist(Camera->GetComponentLocation(), CameraBoom->GetComponentLocation());
	const float Squeeze = 1.f - FMath::Clamp(Arm / SqueezedArm, 0.f, 1.f);
	const float Close = Target ? 1.f - FMath::Clamp(FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) / CloseEnemyDistance, 0.f, 1.f) : 0.f;
	LockOn->PitchOffset = -(Squeeze * SqueezePitch + Close * CloseEnemyPitch);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, BaseFieldOfView + Close * CloseEnemyFieldOfView, DeltaTime, FieldOfViewInterpSpeed));
	// shortcut: the pack's materials have no fade parameter, so the body is switched off instead
	// of dimmed; upgrade with the final character's materials.
	GetMesh()->SetRenderInMainPass(Arm > HideBodyArm);
}

AActor* ADuelPlayerCharacter::GetAttackTarget() const
{
	if (AActor* Locked = LockOn->GetTarget())
	{
		return Locked;
	}
	// Where the player steers; with the stick at rest, where the body faces.
	const FVector Steer = MoveWorld.IsNearlyZero() ? GetActorForwardVector() : MoveWorld.GetSafeNormal2D();
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(SoftTargetHalfAngle));
	AActor* Best = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(SoftTargetRange));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UCombatComponent* Other = *It != this ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		const FVector To = It->GetActorLocation() - GetActorLocation();
		if (Other && !Other->IsDead() && To.SizeSquared2D() < BestDistSq && FVector::DotProduct(Steer, To.GetSafeNormal2D()) >= MinCos)
		{
			BestDistSq = To.SizeSquared2D();
			Best = *It;
		}
	}
	return Best;
}

void ADuelPlayerCharacter::ToggleLockOn()
{
	LockOn->Toggle();
}

void ADuelPlayerCharacter::HandleCombatReset()
{
	LockOn->Release();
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
		// On the next tick: the game mode sets the control rotation to the player start's once
		// more after this call, which left the camera level instead of looking down.
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (AController* OwningController = GetController())
			{
				OwningController->SetControlRotation(FRotator(DefaultCameraPitch, GetActorRotation().Yaw, 0.f));
			}
		}));
	}
	const UDuelInputConfig* Config = UDuelSettings::Get().InputConfig.LoadSynchronous();
	// A bot presses by injecting actions and needs no keys. Without the mapping the keyboard,
	// mouse and pad cannot reach the fighter, so a run is the same whoever touches the desk.
	if (PlayerController && Config && !PlayerController->IsA<APlayerBotController>())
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
	if (!Config->HealAction || !Config->LockOnAction)
	{
		UE_LOG(LogDuel, Error, TEXT("Heal or lock-on has no input action: run Scripts/Editor/BuildInput.py."));
		return;
	}
	Input->BindAction(Config->HealAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::Request, EActionInput::Heal);
	Input->BindAction(Config->LockOnAction, ETriggerEvent::Started, this, &ADuelPlayerCharacter::ToggleLockOn);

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
	if (Input == EActionInput::Dodge && !LockOn->IsLocked() && !Combat->IsGuardHeld() && !Combat->IsActionActive() && !MoveWorld.IsNearlyZero())
	{
		// Free movement: the step goes where the stick points, body first (section 2.5). Locked
		// on or guarding, the body keeps its facing and the step is one of four directions.
		SetActorRotation(FRotator(0.f, MoveWorld.Rotation().Yaw, 0.f));
		Combat->SetMoveIntent(FVector2D(0.f, 1.f));
	}
	Combat->TryActivateOrBuffer(Input, Combat->GetMoveIntent());
}

void ADuelPlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	// The stick is read against the camera; combat wants it against the body. Locked on, it is
	// read against the line to the target instead: the camera stands off to one side of that
	// line, and "forward" has to mean "towards the target".
	const AActor* Locked = LockOn->GetTarget();
	const float StickYaw = Locked ? (Locked->GetActorLocation() - GetActorLocation()).Rotation().Yaw : GetControlRotation().Yaw;
	const FRotationMatrix CameraYaw(FRotator(0.f, StickYaw, 0.f));
	const FVector World = CameraYaw.GetUnitAxis(EAxis::X) * Axis.Y + CameraYaw.GetUnitAxis(EAxis::Y) * Axis.X;
	MoveWorld = World;
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(World);
	Combat->SetMoveIntent(FVector2D(Local.Y, Local.X));
	if (Combat->IsActionActive() || Combat->IsPostureBroken())
	{
		// Attacks and steps move by root motion only: exact distance, predictable spacing.
		// A broken guard roots the fighter: the stagger is a full-body pose.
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
	AddMovementInput(World);
}

void ADuelPlayerCharacter::StopMoving(const FInputActionValue& Value)
{
	MoveWorld = FVector::ZeroVector;
	Combat->SetMoveIntent(FVector2D::ZeroVector);
}

void ADuelPlayerCharacter::Look(const FInputActionValue& Value)
{
	if (LockOn->IsLocked())
	{
		// The camera belongs to the lock while it holds.
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}
