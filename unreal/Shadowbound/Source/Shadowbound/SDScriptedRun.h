#pragma once

#include "CoreMinimal.h"

class ASDFighterActor;

// The runs that play by themselves, to check the game with no one at the controls (the scripted inputs
// themselves are FSDScriptInput):
//   -sdshots=N        a screenshot every N rendered frames into Saved/Shots (from frame -sdshotsfrom=M on)
//   -sdframes=N       the game quits after N frames (300 by default)
//   -sdpreview=a,b,c  the clip preview: those clips played on the left fighter, one after another, then it quits
//   -sdbones          every frame, where each fighter's bones and weapon ends are drawn, into Saved/Shots/bones.txt
namespace sd::fight { class Fight; }
class FSDScriptedRun
{
public:
	void Read(const TCHAR* CommandLine);
	bool IsPreview() const { return Preview.Num() > 0; }
	bool TakesShots() const { return ShotEvery > 0; }
	// a minimized window has a tiny back buffer and a screenshot of it fails: false until it is back
	bool WindowReady(const UWorld* World) const;
	// after a fight frame: its screenshot, and the end of the run
	void AfterFightFrame();
	// one frame of the clip preview on Body: where the camera should look, and the clip's name and time
	// to show; false once every clip has played (the game is told to quit)
	// -sdgrip: each clip of -sdpreview= stopped at its middle, and each hand that holds something seen from three sides
	bool StepGrip(ASDFighterActor* Body, FVector& OutLoc, FRotator& OutRot);
	bool IsGrip() const { return bGrip; }
	bool bGrip = false;
	bool StepPreview(ASDFighterActor* Body, FVector& OutFocus, FString& OutLabel);
	void AfterPreviewFrame();
	// a demo reel's next segment starts now: where each one began goes to Saved/Shots/segments.txt
	void MarkSegment();
	// -sdbones: the pose drawn for the last fight frame (call before the next one is stepped)
	void LogBones(const TArray<TObjectPtr<ASDFighterActor>>& Bodies, const sd::fight::Fight& Fight);

private:
	int32 ShotEvery = 0;
	int32 ShotFrom = 0;      // -sdshotsfrom=N: no screenshots before rendered frame N
	int32 MaxFrames = 300;
	int32 FramesRun = 0;
	double SecondStart = 0.0;   // the frame rate, logged about once a second
	int32 SecondFrames = 0;
	FString ShotDir;
	TArray<int32> SegmentStarts;
	TArray<FString> Preview;
	int32 PreviewIndex = 0;
	int32 PreviewFrame = 0;
	bool bBones = false;
	FString BoneLines;
};
