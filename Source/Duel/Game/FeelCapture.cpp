#include "Game/FeelCapture.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Game/DuelFighter.h"
#include "Game/DuelPlayerCharacter.h"
#include "Game/DuelAnimInstance.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	// The first frames of a session are still streaming textures in; nothing is recorded during them.
	constexpr int32 WarmupFrames = 30;

	FString Vec(const FVector& V)
	{
		return FString::Printf(TEXT("%.1f,%.1f,%.1f"), V.X, V.Y, V.Z);
	}

	FString ActionName(const UCombatComponent* Combat)
	{
		const UActionData* Action = Combat ? Combat->GetCurrentAction() : nullptr;
		return Action ? Action->GetName().Replace(TEXT("DA_"), TEXT("")) : TEXT("-");
	}

	FAutoConsoleCommandWithWorldAndArgs CaptureCommand(TEXT("feel.Capture"),
		TEXT("feel.Capture <name> [frames]: screenshot and measure every frame at a fixed 1/60 s step into Saved/FeelCaptures/<name>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (World && Args.Num() > 0)
			{
				AFeelCapture::Start(World, Args[0], Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 300, false);
			}
		}));
}

AFeelCapture::AFeelCapture()
{
	PrimaryActorTick.bCanEverTick = true;
	// After animation, movement and combat: the row describes the frame that is about to be drawn.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

namespace
{
	/** Which link of the pack's locomotion chains the fighter's base layer is on (EDuelBaseState), or -1. */
	int32 BaseState(const ACharacter* Character)
	{
		const UDuelAnimInstance* Anim = Character ? Cast<UDuelAnimInstance>(Character->GetMesh()->GetAnimInstance()) : nullptr;
		return Anim ? static_cast<int32>(Anim->GetBaseState()) : -1;
	}
}

void AFeelCapture::StartIfRequested(UWorld* World)
{
	FString Requested;
	if (FParse::Value(FCommandLine::Get(), TEXT("FeelCapture="), Requested))
	{
		int32 Frames = 300;
		FParse::Value(FCommandLine::Get(), TEXT("FeelFrames="), Frames);
		Start(World, Requested, Frames, true);
	}
}

AFeelCapture* AFeelCapture::Start(UWorld* World, const FString& InName, int32 InNumFrames, bool bInQuitWhenDone)
{
	if (Get(World))
	{
		return nullptr;
	}
	AFeelCapture* Capture = World->SpawnActorDeferred<AFeelCapture>(StaticClass(), FTransform::Identity);
	Capture->Name = InName;
	Capture->NumFrames = FMath::Max(1, InNumFrames);
	Capture->bQuitWhenDone = bInQuitWhenDone;
	UGameplayStatics::FinishSpawningActor(Capture, FTransform::Identity);
	return Capture;
}

AFeelCapture* AFeelCapture::Get(const UWorld* World)
{
	for (TActorIterator<AFeelCapture> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AFeelCapture::BeginPlay()
{
	Super::BeginPlay();

	Directory = FPaths::ProjectSavedDir() / TEXT("FeelCaptures") / Name;
	IFileManager::Get().DeleteDirectory(*Directory, false, true);
	IFileManager::Get().MakeDirectory(*Directory, true);

	FParse::Value(FCommandLine::Get(), TEXT("FeelOrbit="), OrbitWho);
	FParse::Value(FCommandLine::Get(), TEXT("FeelPosture="), StartPosture);

	// Every frame is exactly 1/60 s of game time however long the screenshot takes.
	FApp::SetFixedDeltaTime(1.0 / 60.0);
	FApp::SetUseFixedTimeStep(true);

	FrameRows = TEXT("frame,time,p_action,p_guard,p_hitstop,b_action,b_guard,b_hitstop,p_x,p_y,p_z,p_speed,p_yaw,b_x,b_y,b_z,b_yaw,")
		TEXT("p_footl_x,p_footl_y,p_footl_z,p_footr_x,p_footr_y,p_footr_z,p_tip_x,p_tip_y,p_tip_z,b_tip_x,b_tip_y,b_tip_z,")
		TEXT("p_posture,b_posture,p_hp,b_hp,p_screen_x,p_screen_y,b_head_y,b_feet_y,both_on_screen,blade_gap,p_base,b_base,b_speed,b_footl_x,b_footl_y,b_footl_z,b_footr_x,b_footr_y,b_footr_z\n");
	EventRows = TEXT("frame,time,kind,who,detail\n");
}

void AFeelCapture::Watch(ADuelFighter* Fighter)
{
	// These fire earlier in the engine frame than this actor ticks, before Frame has been
	// counted up for it: the event belongs to the row that is written later in the same frame.
	const FString Who = Fighter == Player.Get() ? TEXT("player") : TEXT("boss");
	Fighter->GetCombat()->OnActionStarted.AddWeakLambda(this, [this, Who](const UActionData* Action)
	{
		EventRows += FString::Printf(TEXT("%d,%.4f,action,%s,%s\n"), Frame + 1 - WarmupFrames, GetWorld()->GetTimeSeconds(), *Who, *Action->GetName());
	});
	Fighter->GetCombat()->OnHitResolved.AddWeakLambda(this, [this, Who](const FHitResolution& Resolution)
	{
		// Who is the fighter that was struck.
		EventRows += FString::Printf(TEXT("%d,%.4f,hit,%s,%s offset_ms=%.0f contact_time=%.4f\n"), Frame + 1 - WarmupFrames, GetWorld()->GetTimeSeconds(), *Who,
			*StaticEnum<EHitOutcome>()->GetNameStringByValue(static_cast<int64>(Resolution.Outcome)), Resolution.PressOffsetMs, Resolution.HitTime);
	});
}

void AFeelCapture::AddEvent(const TCHAR* Kind, const FString& Detail, bool bFromDrawing)
{
	// Game code runs before this actor counts the frame, drawing code after.
	EventRows += FString::Printf(TEXT("%d,%.4f,%s,-,%s\n"), Frame + (bFromDrawing ? 0 : 1) - WarmupFrames, GetWorld()->GetTimeSeconds(), Kind, *Detail);
}

FString AFeelCapture::DescribeFrame() const
{
	const UCombatComponent* P = Player.IsValid() ? Player->GetCombat() : nullptr;
	const UCombatComponent* B = Boss.IsValid() ? Boss->GetCombat() : nullptr;
	return FString::Printf(TEXT("F%03d  P %s%s%s  B %s%s%s"), Frame - WarmupFrames,
		*ActionName(P), P && P->IsGuardHeld() ? TEXT(" guard") : TEXT(""), P && P->IsInHitstop() ? TEXT(" STOP") : TEXT(""),
		*ActionName(B), B && B->IsGuardHeld() ? TEXT(" guard") : TEXT(""), B && B->IsInHitstop() ? TEXT(" STOP") : TEXT(""));
}

void AFeelCapture::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!Player.IsValid())
	{
		for (TActorIterator<ADuelFighter> It(GetWorld()); It; ++It)
		{
			TWeakObjectPtr<ADuelFighter>& Slot = It->IsA<ADuelPlayerCharacter>() ? Player : Boss;
			if (!Slot.IsValid())
			{
				Slot = *It;
				Watch(*It);
			}
		}
	}

	++Frame;
	if (Frame <= WarmupFrames)
	{
		return;
	}
	const int32 Recorded = Frame - WarmupFrames;
	if (Recorded == 1 && StartPosture > 0.f && Player.IsValid())
	{
		Player->GetCombat()->AddPosture(StartPosture, false);
	}
	if (const ADuelFighter* Subject = OrbitWho == TEXT("boss") ? Boss.Get() : OrbitWho == TEXT("player") ? Player.Get() : nullptr)
	{
		// From behind, from its right, from the front, from its left.
		if (!OrbitCamera)
		{
			OrbitCamera = GetWorld()->SpawnActor<ACameraActor>();
			OrbitCamera->GetCameraComponent()->SetFieldOfView(45.f);
			OrbitCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
			GetWorld()->GetFirstPlayerController()->SetViewTarget(OrbitCamera);
			// The other fighter would stand in the way of the view from the front.
			if (ADuelFighter* Other = Subject == Boss.Get() ? Player.Get() : Boss.Get())
			{
				Other->SetActorHiddenInGame(true);
			}
		}
		const FVector Centre = Subject->GetActorLocation() + FVector(0.f, 0.f, 25.f * Subject->GetActorScale3D().Z);
		const FVector Away = FRotator(0.f, Subject->GetActorRotation().Yaw + 180.f + 90.f * ((Recorded / 30) % 4), 0.f).Vector();
		const FVector Eye = Centre + Away * 330.f * Subject->GetActorScale3D().X + FVector(0.f, 0.f, 30.f);
		OrbitCamera->SetActorLocationAndRotation(Eye, (Centre - Eye).Rotation());
	}

	const ADuelFighter* P = Player.Get();
	const ADuelFighter* B = Boss.Get();
	const UCombatComponent* PC = P ? P->GetCombat() : nullptr;
	const UCombatComponent* BC = B ? B->GetCombat() : nullptr;

	// A guard press is an event of its own: latency is measured from it.
	if (PC && PC->GetDeflectPressTime() > LastPressTime + 1.e-6)
	{
		LastPressTime = PC->GetDeflectPressTime();
		EventRows += FString::Printf(TEXT("%d,%.4f,guard_press,player,press_time=%.4f\n"), Frame - WarmupFrames, GetWorld()->GetTimeSeconds(), LastPressTime);
	}

	const auto Socket = [](const ADuelFighter* Fighter, FName Name)
	{
		return Fighter ? Fighter->GetMesh()->GetSocketLocation(Name) : FVector::ZeroVector;
	};
	// Where the fighters are on the screen, as fractions of its size.
	FVector2D PlayerOnScreen(-1.0, -1.0);
	float BossHead = -1.f;
	float BossFeet = -1.f;
	bool bBothOnScreen = false;
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (Controller && GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		const auto Project = [Controller, &Size](const FVector& World, FVector2D& Out)
		{
			FVector2D Pixels;
			const bool bInFront = Controller->ProjectWorldLocationToScreen(World, Pixels);
			Out = Size.X > 0.0 ? Pixels / Size : FVector2D(-1.0, -1.0);
			return bInFront && Out.X >= 0.0 && Out.X <= 1.0 && Out.Y >= 0.0 && Out.Y <= 1.0;
		};
		const auto Whole = [&Project](const ADuelFighter* Fighter, FVector2D& Head, FVector2D& Feet)
		{
			const float HalfHeight = Fighter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const bool bHead = Project(Fighter->GetActorLocation() + FVector(0.f, 0.f, HalfHeight), Head);
			const bool bFeet = Project(Fighter->GetActorLocation() - FVector(0.f, 0.f, HalfHeight), Feet);
			return bHead && bFeet;
		};
		FVector2D Head;
		FVector2D Feet;
		const bool bPlayerWhole = P && Whole(P, Head, Feet);
		if (P)
		{
			Project(P->GetActorLocation(), PlayerOnScreen);
		}
		const bool bBossWhole = B && Whole(B, Head, Feet);
		if (B)
		{
			BossHead = Head.Y;
			BossFeet = Feet.Y;
		}
		bBothOnScreen = bPlayerWhole && bBossWhole;
	}

	// Distance between the two blades as drawn: what "the blades meet" is measured by.
	float BladeGap = -1.f;
	if (P && B && PC && BC)
	{
		FVector OnPlayer;
		FVector OnBoss;
		FMath::SegmentDistToSegmentSafe(Socket(P, PC->GetData().WeaponBaseSocket), Socket(P, PC->GetData().WeaponTipSocket),
			Socket(B, BC->GetData().WeaponBaseSocket), Socket(B, BC->GetData().WeaponTipSocket), OnPlayer, OnBoss);
		BladeGap = FVector::Dist(OnPlayer, OnBoss);
	}

	FrameRows += FString::Printf(TEXT("%d,%.4f,%s,%d,%d,%s,%d,%d,%s,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%s,%s,%s,%s,%.1f,%.1f,%.0f,%.0f,%.3f,%.3f,%.3f,%.3f,%d,%.1f,%d,%d,%.1f,%s,%s\n"),
		Recorded, GetWorld()->GetTimeSeconds(),
		*ActionName(PC), static_cast<int32>(PC && PC->IsGuardHeld()), static_cast<int32>(PC && PC->IsInHitstop()), *ActionName(BC), static_cast<int32>(BC && BC->IsGuardHeld()), static_cast<int32>(BC && BC->IsInHitstop()),
		*Vec(P ? P->GetActorLocation() : FVector::ZeroVector), P ? P->GetVelocity().Size2D() : 0.f, P ? P->GetActorRotation().Yaw : 0.f,
		B ? B->GetActorLocation().X : 0.f, B ? B->GetActorLocation().Y : 0.f, B ? B->GetActorLocation().Z : 0.f, B ? B->GetActorRotation().Yaw : 0.f,
		*Vec(Socket(P, TEXT("foot_l"))), *Vec(Socket(P, TEXT("foot_r"))),
		*Vec(Socket(P, PC ? PC->GetData().WeaponTipSocket : NAME_None)), *Vec(Socket(B, BC ? BC->GetData().WeaponTipSocket : NAME_None)),
		PC ? PC->GetPosture() : 0.f, BC ? BC->GetPosture() : 0.f, PC ? PC->GetHealth() : 0.f, BC ? BC->GetHealth() : 0.f,
		PlayerOnScreen.X, PlayerOnScreen.Y, BossHead, BossFeet, static_cast<int32>(bBothOnScreen), BladeGap,
		BaseState(P), BaseState(B),
		B ? B->GetVelocity().Size2D() : 0.f, *Vec(Socket(B, TEXT("foot_l"))), *Vec(Socket(B, TEXT("foot_r"))));

	FScreenshotRequest::RequestScreenshot(Directory / FString::Printf(TEXT("frame_%04d.png"), Recorded), true, false);

	if (Recorded >= NumFrames)
	{
		Finish();
	}
}

void AFeelCapture::Finish()
{
	FFileHelper::SaveStringToFile(FrameRows, *(Directory / TEXT("frames.csv")));
	FFileHelper::SaveStringToFile(EventRows, *(Directory / TEXT("events.csv")));
	FApp::SetUseFixedTimeStep(false);
	SetActorTickEnabled(false);
	if (bQuitWhenDone)
	{
		// A few more frames so the last screenshot is on disk before the process goes.
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, []() { FPlatformMisc::RequestExit(false); }, 0.5f, false);
	}
	else
	{
		Destroy();
	}
}
