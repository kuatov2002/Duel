#include "Game/DuelPlayerCharacter.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Game/DuelBossCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Combat/CombatantData.h"
#include "Combat/DuelGameplayTags.h"
#include "Combat/WeaponTraceComponent.h"
#include "Duel.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelMenu.h"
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
	// Speeds are the pack's: the locomotion clips carry root motion and move the capsule
	// (DECISIONS, D46). Only turning is the game's.
	// REFERENCE_SPEC, H: a turn on the spot takes no more than 0.2 s, so 180 degrees need 900 a second.
	constexpr float FreeTurnRate = 900.f;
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
	// The body turns by Tick's rules: to the stick when free, to the target when locked on, to the
	// camera when guarding. It travels only by the root motion of its clips.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;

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
	Combat->OnActionStarted.AddUObject(this, &ADuelPlayerCharacter::HandleActionStarted);
	if (ADuelGameMode* GameMode = GetWorld()->GetAuthGameMode<ADuelGameMode>())
	{
		GameMode->RegisterPlayer(Combat);
	}
}

bool ADuelPlayerCharacter::IsMovingFree() const
{
	return !LockOn->IsLocked() && !Combat->IsGuardHeld();
}

void ADuelPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const AActor* Target = LockOn->GetTarget();
	// During an action the body turns only as far as the action's tracking windows allow
	// (REFERENCE_SPEC, H): freely in the wind-up, slowly up to the end of the damage window,
	// not at all in the recovery.
	if (Combat->IsActionActive())
	{
		const AActor* Aim = GetAttackTarget();
		TurnTowards(Aim ? Aim->GetActorLocation() - GetActorLocation() : MoveWorld, Combat->GetTrackingRate(), DeltaTime);
	}
	else if (Target)
	{
		// Locked on, the body faces the target: the camera looks past it to one side
		// (ULockOnComponent::YawOffset), and the guard arc must be centred on the opponent.
		TurnTowards(Target->GetActorLocation() - GetActorLocation(), LockedTurnRate, DeltaTime);
	}
	else if (Combat->IsGuardHeld())
	{
		// Guarding without a lock, the body keeps to the camera and the legs strafe under the guard.
		TurnTowards(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector(), LockedTurnRate, DeltaTime);
	}
	else if (!MoveWorld.IsNearlyZero() && !Combat->IsPostureBroken() && !Combat->IsAirborne())
	{
		TurnTowards(MoveWorld, FreeTurnRate, DeltaTime);
	}
	// The stick in the body's own frame, every frame: the body turns under a held stick.
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(MoveWorld);
	Combat->SetMoveIntent(FVector2D(Local.Y, Local.X));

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
	if (Input == EActionInput::Dodge && TryCounter())
	{
		return;
	}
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
	// Only the intent is recorded: the clips move the body, Tick turns it.
	MoveWorld = World;
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(World);
	Combat->SetMoveIntent(FVector2D(Local.Y, Local.X));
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
	const FDuelMenu& Settings = FDuelMenu::Get();
	const FVector2D Axis = Value.Get<FVector2D>() * Settings.LookSensitivity;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Settings.bInvertY ? -Axis.Y : Axis.Y);
}

bool ADuelPlayerCharacter::TryCounter()
{
	const UActionData* Counter = Combat->GetData().CounterAction;
	const ADuelBossCharacter* Boss = Cast<ADuelBossCharacter>(GetAttackTarget());
	Combat->RefreshWindows();
	// Wherever a step could start, the counter can: out of the stance, and out of an action that a dodge may cut short.
	const bool bFree = !Combat->IsActionActive() || Combat->StateTags.HasTagExact(DuelTags::Window_Cancel_Dodge);
	if (!Counter || !Boss || !bFree || Combat->IsAirborne() || Combat->IsPostureBroken() || !Boss->IsThrustIncoming())
	{
		return false;
	}
	// Into the thrust, as in Sekiro: the stick at rest or pointing at the boss, not away or aside.
	const FVector ToBoss = (Boss->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!MoveWorld.IsNearlyZero() && FVector::DotProduct(MoveWorld.GetSafeNormal2D(), ToBoss) < 0.5f)
	{
		return false;
	}
	SetActorRotation(FRotator(0.f, ToBoss.Rotation().Yaw, 0.f));
	Combat->StartAction(Counter);
	return true;
}

void ADuelPlayerCharacter::HandleActionStarted(const UActionData* Action)
{
	// The pack has no clip for drinking: the heal is the stance held, with its sound and light (DECISIONS, D49).
	const UCombatantData& D = Combat->GetData();
	if (Action && Action->HealFraction > 0.f)
	{
		if (D.HealSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, D.HealSound, GetActorLocation());
		}
		if (D.HealEffect)
		{
			// The pack's embers loop: they burn for the length of the heal and die out.
			if (UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(D.HealEffect, GetMesh(), TEXT("spine_03"), FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true))
			{
				FTimerHandle Handle;
				GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Effect, [Effect]() { Effect->Deactivate(); }), 0.9f, false);
			}
		}
	}
}
