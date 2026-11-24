#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FeelCapture.generated.h"

class ACameraActor;
class ADuelFighter;
struct FHitResolution;

/**
 * Records what a stretch of play looks and measures like, frame by frame: a screenshot of every
 * frame, a row of numbers for every frame (positions, blade tips, feet, hitstop, framing) and a
 * list of events (presses, actions, hits). Scripts/MakeContactSheet.py turns the screenshots
 * into sheets of 56 frames around a contact; Scripts/AnalyzeFeel.py turns the numbers into the
 * proxies of Docs/FEEL_REPORT.md.
 *
 * The game runs at a fixed 1/60 s step while this is on, so frame N is the same moment on every
 * machine and a capture can be compared with the one before a change.
 *
 * Start with the console command `feel.Capture <name> [frames]`, or from the command line with
 * -FeelCapture=<name> [-FeelFrames=<n>], which also quits when the capture is done.
 * Output: Saved/FeelCaptures/<name>/.
 */
UCLASS(NotPlaceable)
class DUEL_API AFeelCapture : public AActor
{
	GENERATED_BODY()

public:
	AFeelCapture();

	/** Starts a capture if the command line asks for one. Called by the game mode when play starts. */
	static void StartIfRequested(UWorld* World);
	static AFeelCapture* Start(UWorld* World, const FString& Name, int32 NumFrames, bool bQuitWhenDone);

	/** The running capture of a world, or null. The HUD stamps its frame number on the picture. */
	static AFeelCapture* Get(const UWorld* World);

	int32 GetFrame() const { return Frame; }
	FString DescribeFrame() const;

	/** Adds a line to the event list at the current frame. Feedback code reports what it spawned here. */
	void AddEvent(const TCHAR* Kind, const FString& Detail, bool bFromDrawing = false);

	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	void Finish();
	void Watch(ADuelFighter* Fighter);

	FString Name;
	FString Directory;
	int32 NumFrames = 300;
	int32 Frame = 0;
	bool bQuitWhenDone = false;

	/** -FeelOrbit=player|boss: the view walks round that fighter, a quarter turn every half second (pose checks). */
	FString OrbitWho;
	UPROPERTY()
	TObjectPtr<ACameraActor> OrbitCamera;
	/** -FeelPosture=<n>: the player starts the capture with this much posture (to see the bar near its limit). */
	float StartPosture = 0.f;

	TWeakObjectPtr<ADuelFighter> Player;
	TWeakObjectPtr<ADuelFighter> Boss;
	double LastPressTime = -1.e9;

	FString FrameRows;
	FString EventRows;
};
