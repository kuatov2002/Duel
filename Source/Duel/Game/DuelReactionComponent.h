#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DuelReactionComponent.generated.h"

/**
 * One damped spring on a rotation: kicked with an angular velocity, it swings out and comes
 * back. Integrated with semi-implicit Euler, which stays stable at any frame rate we run at.
 */
struct FAngularSpring
{
	/** Rotation vector in degrees (axis times angle), and its rate of change. */
	FVector Angle = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;

	/** Swings out by PeakDegrees around Axis, reaching the peak PeakSeconds from now. */
	void Kick(const FVector& Axis, float PeakDegrees, float PeakSeconds);
	void Step(float DeltaTime, float PeakSeconds, float DampingRatio);
};

/**
 * The procedural layer over the animation (REFERENCE_SPEC, A and C): the short flick of the
 * sword on a guard press, the kick the weapon gets when a blow is deflected, and being thrown
 * back at the end of a deflected series.
 *
 * It only produces one small rotation per frame. UDuelAnimInstance adds that rotation to a
 * few bones of the sword arm after everything else has been evaluated, montage slots included,
 * so it shows on top of any pose and never replaces one.
 *
 * It runs on the owner's clock: hitstop holds the swing where it is and releases it afterwards.
 */
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class DUEL_API UDuelReactionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDuelReactionComponent();

	/** The sword flicks up and to one side: Side +1 is the fighter's right, -1 its left. */
	void AddFlick(float Side, float Strength = 1.f);

	/** The sword is knocked along a world direction, e.g. back the way the blow came from. */
	void AddRecoil(const FVector& ImpulseDirWorld, float Strength);

	/** Thrown back: the repelled action from the fighter's data, a hard recoil and a slide backwards. */
	void PlayRepelled(float Duration);

	/**
	 * Puts the montage back to the moment of contact and redraws the pose now. A frame is
	 * 17 ms and a blade crosses half a metre in it: without this the hitstop would show the
	 * blade wherever the frame happened to end, usually inside the other fighter.
	 */
	void HoldAtMontageTime(float MontageTime);

	/** This fighter's blade as drawn right now. False if it has none. */
	bool GetBlade(FVector& OutBase, FVector& OutTip) const;

	/**
	 * Steel on steel: turns the sword arm at once so that this fighter's blade lies on the other
	 * blade, redraws the pose, and lets the arm spring back afterwards. OutPoint is where the
	 * blades touch, OutGap how far apart they still are there (0 when they meet).
	 */
	bool MeetBlade(const FVector& OtherBase, const FVector& OtherTip, FVector& OutPoint, float& OutGap);

	/** The rotation to add right now, as a rotation vector in degrees in the actor's own frame. */
	FVector GetRotationVector() const { return Flick.Angle + Recoil.Angle; }
	/** How far the flick and the recoil hold the sword tip from where the animation alone would put it, in cm. Measured by FeelCapture. */
	float GetTipOffset() const;
	/** The turn that lays blade on blade, for the meet bone alone; same form. */
	FVector GetMeetRotation() const { return Meet.Angle; }

	// REFERENCE_SPEC, A: the flick peaks 60-90 ms after the press and is over in 200-300 ms.
	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "s"))
	float FlickPeakSeconds = 0.075f;

	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "deg"))
	float FlickDegrees = 14.f;

	// REFERENCE_SPEC, C: the weapon is knocked back 10-20 degrees in 100-150 ms, then springs back.
	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "s"))
	float RecoilPeakSeconds = 0.14f;

	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "deg"))
	float RecoilDegrees = 15.f;

	/** 1 = comes back without overshoot; lower rings like a spring. */
	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (ClampMin = 0.1, ClampMax = 1.5))
	float DampingRatio = 0.8f;

	/** The turn that lays blade on blade springs back with this time constant, and is never larger than this. */
	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "s"))
	float MeetReturnSeconds = 0.07f;

	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "deg"))
	float MaxMeetDegrees = 180.f;

	/** How far a repelled fighter slides back. */
	UPROPERTY(EditAnywhere, Category = "Reaction", meta = (Units = "cm"))
	float RepelDistance = 70.f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Axis (in the actor's frame) that swings the sword tip along a world direction. */
	FVector AxisToMoveTip(const FVector& WorldDirection) const;

	void RedrawPose() const;

	FAngularSpring Flick;
	FAngularSpring Recoil;
	FAngularSpring Meet;

	FVector RepelDirection = FVector::ZeroVector;
	float RepelSeconds = 0.f;
	float RepelElapsed = 0.f;
};
