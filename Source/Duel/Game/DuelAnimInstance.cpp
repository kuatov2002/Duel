#include "Game/DuelAnimInstance.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimSequenceBase.h"
#include "BlendStack/AnimNode_BlendStack.h"
#include "Animation/AnimationAsset.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Game/DuelFighter.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	// Below this tilt the stick is at rest: no step is started for a twitch.
	constexpr float MoveDeadZone = 0.3f;
	// A stop or a landing gives way to a new start once this much of it has played.
	constexpr float MinStopSeconds = 0.1f;

	bool IsGuardState(EDuelBaseState S)
	{
		return S >= EDuelBaseState::GuardStart && S <= EDuelBaseState::GuardMoveStop && S != EDuelBaseState::GuardEnd;
	}
}

UDuelAnimInstance::UDuelAnimInstance()
{
	// The pack's locomotion clips carry the travel; the capsule takes it from them (DECISIONS, D46).
	RootMotionMode = ERootMotionMode::RootMotionFromEverything;
}

void UDuelAnimInstance::Enter(EDuelBaseState NewState, UAnimationAsset* Asset, bool bLoop, float BlendTime, float PlayRate, float InStartTime)
{
	State = NewState;
	StateTime = 0.f;
	StartTime = InStartTime;
	if (Asset)
	{
		BaseAsset = Asset;
	}
	bBaseLoop = bLoop;
	BaseBlendTime = BlendTime;
	BasePlayRate = PlayRate;
}

float UDuelAnimInstance::OneShotLeft() const
{
	const UAnimSequenceBase* Clip = Cast<UAnimSequenceBase>(BaseAsset);
	return Clip ? (Clip->GetPlayLength() - StartTime) / FMath::Max(BasePlayRate, 0.01f) - StateTime : 0.f;
}

void UDuelAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const ADuelFighter* Fighter = Cast<ADuelFighter>(TryGetPawnOwner());
	const UCombatComponent* Combat = Fighter ? Fighter->GetCombat() : nullptr;
	if (!Combat)
	{
		return;
	}
	const FVector Velocity = Fighter->GetVelocity();
	Speed = Velocity.Size2D() / Fighter->GetActorScale3D().X;
	if (Speed > 10.f)
	{
		const FVector Local = Fighter->GetActorTransform().InverseTransformVectorNoScale(Velocity);
		Direction = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	}
	const UCharacterMovementComponent* Movement = Fighter->GetCharacterMovement();
	bIsInAir = Movement && Movement->IsFalling();

	UpdateState(Combat->GetData().AnimSet, *Combat, DeltaSeconds);

	// Game thread, before this frame's animation update: the node blends to a new asset when it changes.
	if (FAnimNode_BlendStack* Node = FindBlendStack())
	{
		Node->AnimationAsset = BaseAsset;
		Node->AnimationTime = StartTime;
		Node->bLoop = bBaseLoop;
		Node->BlendTime = BaseBlendTime;
		Node->WantedPlayRate = BasePlayRate;
		Node->BlendParameters = BaseBlendParameters;
		Node->BlendspaceUpdateMode = EBlendStack_BlendspaceUpdateMode::UpdateActiveOnly;
	}
}

FAnimNode_BlendStack* UDuelAnimInstance::FindBlendStack()
{
	if (!BlendStackNode)
	{
		if (const IAnimClassInterface* AnimClass = IAnimClassInterface::GetFromClass(GetClass()))
		{
			for (const FStructProperty* Property : AnimClass->GetAnimNodeProperties())
			{
				if (Property->Struct->IsChildOf(FAnimNode_BlendStack::StaticStruct()))
				{
					BlendStackNode = Property->ContainerPtrToValuePtr<FAnimNode_BlendStack>(this);
					break;
				}
			}
		}
	}
	return BlendStackNode;
}

void UDuelAnimInstance::UpdateState(const FFighterAnimSet& Set, const UCombatComponent& Combat, float DeltaSeconds)
{
	StateTime += DeltaSeconds;
	const ADuelFighter* Fighter = Cast<ADuelFighter>(TryGetPawnOwner());
	const FVector2D Intent = Combat.GetMoveIntent();
	const bool bActing = Combat.IsActionActive() || Combat.IsPostureBroken() || Combat.IsDead();
	const bool bWantsMove = Intent.Size() > MoveDeadZone && !bActing;
	const float IntentDegrees = FMath::RadiansToDegrees(FMath::Atan2(Intent.X, Intent.Y));
	const bool bGuard = Combat.IsGuardHeld() && !bActing;
	const bool bFree = Fighter && Fighter->IsMovingFree();
	const float B = Set.BlendTime;
	BaseBlendParameters = FVector(IntentDegrees, 0.f, 0.f);

	// An action (montage) covers the whole body. Underneath, the base keeps the stance, and when
	// the action ends the chain picks up from the stance, or straight from the loop if the stick is held.
	if (bActing)
	{
		if (State != EDuelBaseState::Idle && State != EDuelBaseState::Guard)
		{
			Enter(EDuelBaseState::Idle, Set.Idle, true, B);
		}
		bWasActing = true;
		return;
	}
	const bool bJustActed = bWasActing;
	bWasActing = false;

	// --- Air: jump start -> loop -> land.
	if (bIsInAir)
	{
		if (State != EDuelBaseState::JumpStart && State != EDuelBaseState::Air)
		{
			const bool bRising = Fighter && Fighter->GetVelocity().Z > 0.f;
			if (bRising && Set.JumpStart)
			{
				Enter(EDuelBaseState::JumpStart, Set.JumpStart, false, B);
			}
			else
			{
				Enter(EDuelBaseState::Air, Set.JumpLoop, true, B);
			}
		}
		else if (State == EDuelBaseState::JumpStart && OneShotLeft() <= B)
		{
			Enter(EDuelBaseState::Air, Set.JumpLoop, true, B);
		}
		return;
	}
	if (State == EDuelBaseState::JumpStart || State == EDuelBaseState::Air)
	{
		Enter(EDuelBaseState::Land, Set.JumpLand ? Set.JumpLand.Get() : Set.Idle.Get(), false, 0.05f);
	}

	// --- Guard: guard start -> loop -> end; moving behind it: start -> loop -> stop.
	if (bGuard)
	{
		const bool bCanWalk = Set.GuardMoveLoop != nullptr;
		if (bWantsMove && bCanWalk)
		{
			const bool bInMove = State == EDuelBaseState::GuardMoveStart || State == EDuelBaseState::GuardMove;
			if (!bInMove)
			{
				// From the guard at rest the pack starts the walk; from any other walk the loop is joined directly.
				UAnimSequenceBase* GuardStartClip = Set.GuardMoveStarts.Pick(IntentDegrees);
				if ((State == EDuelBaseState::Guard || State == EDuelBaseState::GuardMoveStop) && GuardStartClip)
				{
					Enter(EDuelBaseState::GuardMoveStart, GuardStartClip, false, B);
				}
				else
				{
					Enter(EDuelBaseState::GuardMove, Set.GuardMoveLoop, true, State == EDuelBaseState::Move ? Set.GuardBlendIn : B);
				}
				MoveDirection = IntentDegrees;
			}
			else if (State == EDuelBaseState::GuardMoveStart && OneShotLeft() <= B)
			{
				Enter(EDuelBaseState::GuardMove, Set.GuardMoveLoop, true, B);
			}
			if (State == EDuelBaseState::GuardMove)
			{
				MoveDirection = IntentDegrees;
			}
			return;
		}
		switch (State)
		{
		case EDuelBaseState::GuardStart:
			if (OneShotLeft() <= B)
			{
				Enter(EDuelBaseState::Guard, Set.GuardLoop, true, B);
			}
			break;
		case EDuelBaseState::Guard:
			break;
		case EDuelBaseState::GuardMoveStart:
		case EDuelBaseState::GuardMove:
		{
			UAnimSequenceBase* Stop = Set.GuardMoveStops.Pick(MoveDirection);
			Enter(Stop ? EDuelBaseState::GuardMoveStop : EDuelBaseState::Guard, Stop ? Stop : Set.GuardLoop.Get(), !Stop, B);
			break;
		}
		case EDuelBaseState::GuardMoveStop:
			if (OneShotLeft() <= B)
			{
				Enter(EDuelBaseState::Guard, Set.GuardLoop, true, B);
			}
			break;
		default:
			// The guard comes up at once from whatever the body was doing (REFERENCE_SPEC, A).
			if (Set.GuardStart)
			{
				Enter(EDuelBaseState::GuardStart, Set.GuardStart, false, Set.GuardBlendIn, Set.GuardStartRate, Set.GuardStartOffset);
			}
			else
			{
				Enter(EDuelBaseState::Guard, Set.GuardLoop, true, Set.GuardBlendIn);
			}
			break;
		}
		return;
	}
	if (IsGuardState(State))
	{
		// Guard released: the pack's guard end, unless the stick is held, then the walk takes over.
		if (bWantsMove || !Set.GuardEnd)
		{
			Enter(EDuelBaseState::Idle, Set.Idle, true, B);
		}
		else
		{
			Enter(EDuelBaseState::GuardEnd, Set.GuardEnd, false, B);
		}
	}

	// --- Moving: start -> loop -> stop.
	UAnimationAsset* Loop = bFree ? Set.RunLoop.Get() : Set.StrafeLoop.Get();
	if (bFree)
	{
		// Free movement turns the body to the stick and runs forward.
		BaseBlendParameters.X = 0.f;
	}
	if (bWantsMove)
	{
		const float MoveDegrees = bFree ? 0.f : IntentDegrees;
		switch (State)
		{
		case EDuelBaseState::Start:
			if (bFree != bFreeMove)
			{
				Enter(EDuelBaseState::Move, Loop, true, B);
			}
			else if (OneShotLeft() <= B)
			{
				Enter(EDuelBaseState::Move, Loop, true, B);
			}
			break;
		case EDuelBaseState::Move:
			if (bFree != bFreeMove)
			{
				Enter(EDuelBaseState::Move, Loop, true, B);
			}
			break;
		case EDuelBaseState::Stop:
		case EDuelBaseState::Land:
		case EDuelBaseState::GuardEnd:
			if (StateTime < MinStopSeconds)
			{
				break;
			}
			[[fallthrough]]; // a fresh start
		default:
		{
			UAnimSequenceBase* StartClip = bFree ? Set.RunStart.Get() : Set.StrafeStarts.Pick(MoveDegrees);
			if (bJustActed || !StartClip)
			{
				Enter(EDuelBaseState::Move, Loop, true, B);
			}
			else
			{
				Enter(EDuelBaseState::Start, StartClip, false, B);
			}
			break;
		}
		}
		bFreeMove = bFree;
		MoveDirection = MoveDegrees;
		return;
	}

	switch (State)
	{
	case EDuelBaseState::Start:
	case EDuelBaseState::Move:
	{
		UAnimSequenceBase* Stop = bFreeMove ? Set.RunStop.Get() : Set.StrafeStops.Pick(MoveDirection);
		if (Stop)
		{
			Enter(EDuelBaseState::Stop, Stop, false, B);
		}
		else
		{
			Enter(EDuelBaseState::Idle, Set.Idle, true, B);
		}
		break;
	}
	case EDuelBaseState::Stop:
	case EDuelBaseState::Land:
	case EDuelBaseState::GuardEnd:
		if (OneShotLeft() <= B)
		{
			Enter(EDuelBaseState::Idle, Set.Idle, true, B);
		}
		break;
	case EDuelBaseState::Idle:
		if (!BaseAsset)
		{
			Enter(EDuelBaseState::Idle, Set.Idle, true, 0.f);
		}
		break;
	default:
		Enter(EDuelBaseState::Idle, Set.Idle, true, B);
		break;
	}
}
