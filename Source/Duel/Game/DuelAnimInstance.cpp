#include "Game/DuelAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Game/DuelReactionComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"

void FDuelAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	// Game thread: take a copy of what the worker thread will need.
	ReactionRotation = FVector::ZeroVector;
	MeetRotation = FVector::ZeroVector;
	const USkeletalMeshComponent* Mesh = InAnimInstance->GetSkelMeshComponent();
	const AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
	const UDuelReactionComponent* Reaction = Owner ? Owner->FindComponentByClass<UDuelReactionComponent>() : nullptr;
	const UCombatComponent* Combat = Owner ? Owner->FindComponentByClass<UCombatComponent>() : nullptr;
	if (!Reaction || !Combat)
	{
		return;
	}
	// The component speaks in the actor's frame; the pose is in the mesh component's.
	ReactionRotation = Mesh->GetRelativeRotation().UnrotateVector(Reaction->GetRotationVector());
	MeetRotation = Mesh->GetRelativeRotation().UnrotateVector(Reaction->GetMeetRotation());
	MeetBone = Combat->GetData().BladeMeetBone;
	ReactionBones.Reset();
	for (const FReactionBone& Bone : Combat->GetData().ReactionBones)
	{
		ReactionBones.Emplace(Bone.Bone, Bone.Weight);
	}
}

bool FDuelAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	// The graph first, slots and all.
	EvaluateAnimationNode(Output);

	const float Degrees = ReactionRotation.Size();
	const float MeetDegrees = MeetRotation.Size();
	if ((Degrees < 0.01f && MeetDegrees < 0.01f) || ReactionBones.Num() == 0)
	{
		return true;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	FCSPose<FCompactPose> Pose;
	Pose.InitPose(Output.Pose);
	// Turns one bone in component space; SafeSetCSBoneTransforms carries its children along.
	const auto Turn = [&Bones, &Pose](FName BoneName, const FVector& Axis, float Angle)
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(BoneName);
		const FCompactPoseBoneIndex Index = MeshIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
		if (Index != INDEX_NONE)
		{
			FTransform Transform = Pose.GetComponentSpaceTransform(Index);
			Transform.SetRotation(FQuat(Axis, FMath::DegreesToRadians(Angle)) * Transform.GetRotation());
			Pose.SafeSetCSBoneTransforms({ FBoneTransform(Index, Transform) });
		}
	};
	if (Degrees >= 0.01f)
	{
		// Parent first (the data lists them that way): each bone takes its share.
		for (const TPair<FName, float>& Bone : ReactionBones)
		{
			Turn(Bone.Key, ReactionRotation / Degrees, Degrees * Bone.Value);
		}
	}
	if (MeetDegrees >= 0.01f)
	{
		// Last, so that everything below the meet bone turns with it as one rigid piece: the
		// turn was measured on the pose as it was drawn.
		Turn(MeetBone, MeetRotation / MeetDegrees, MeetDegrees);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Output.Pose);
	return true;
}

void UDuelAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const APawn* Pawn = TryGetPawnOwner();
	if (!Pawn)
	{
		return;
	}
	const FVector Velocity = Pawn->GetVelocity();
	// In the body's own measure: a body scaled up takes longer strides, so the same clip covers more ground.
	Speed = Velocity.Size2D() / Pawn->GetActorScale3D().X;

	// Below walking pace the direction of a tiny velocity is noise and would make the feet
	// flick between strafe clips; keep the last meaningful direction instead.
	if (Speed > 10.f)
	{
		const FVector Local = Pawn->GetActorTransform().InverseTransformVectorNoScale(Velocity);
		Direction = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	}

	const UPawnMovementComponent* Movement = Pawn->GetMovementComponent();
	bIsInAir = Movement && Movement->IsFalling();
}
