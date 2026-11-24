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
	if (Degrees < 0.01f || ReactionBones.Num() == 0)
	{
		return true;
	}
	const FVector Axis = ReactionRotation / Degrees;
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	FCSPose<FCompactPose> Pose;
	Pose.InitPose(Output.Pose);
	// Parent first (the data lists them that way): each bone turns in component space by its
	// share, and SafeSetCSBoneTransforms carries its children along.
	for (const TPair<FName, float>& Bone : ReactionBones)
	{
		const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Bone.Key);
		const FCompactPoseBoneIndex Index = MeshIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		FTransform Transform = Pose.GetComponentSpaceTransform(Index);
		Transform.SetRotation(FQuat(Axis, FMath::DegreesToRadians(Degrees * Bone.Value)) * Transform.GetRotation());
		Pose.SafeSetCSBoneTransforms({ FBoneTransform(Index, Transform) });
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
	Speed = Velocity.Size2D();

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
