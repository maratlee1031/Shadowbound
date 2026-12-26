#pragma once

#include "CoreMinimal.h"
#include "SDFaceLight.h"
#include "SDFightPart.h"
#include "SDWinShot.generated.h"

class ACameraActor;

// The round's winner (ISDFightHost::PlayWinShot): a cut to it alone, framed and lit as in the match's opening
// (FSDHeroShot) but on its own side of the picture. The camera creeps in. Who won is written on the other side (USDAnnouncer, Winner).
// Straight out of an execution's film there is no cut: its last picture goes on into this one, and the winner straightens
// up out of what it was doing (Come; the camera's way there is USDFightCamera::GoOn).
// It is up until the next round, or behind the match's result. While it is on it frames the camera's picture
// (USDFightCamera asks it).
UCLASS()
class USDWinShot : public USDFightPart
{
	GENERATED_BODY()

public:
	virtual void Watch(const sd::fight::Fight& InFight) override;
	// on to this fighter (its lights go on Camera; InLamps: how much stronger they are on this stage)
	// (bInGoesOn: out of the film's last picture, which is still up)
	void Play(int32 InWinner, const FString& CharacterId, ACameraActor* Camera, float InLamps, bool bInGoesOn = false);
	void Stop();
	// before it: the picture there is goes down into the dark (0: as it is, 1: black). Out of it the winner comes, its
	// edge first and then its face
	void Sink(float Share);
	bool IsOn() const { return Winner >= 0; }
	// how far the picture has come from the film's last one (0) to its own (1)
	double Come() const;
	const FVector& Middle() const { return Aim; }   // what it looks at
	// the winner's pose and lights this frame
	void Advance(float DeltaSeconds);
	// the picture, and how far off what is sharp in it is (cm)
	void Frame(FVector& Loc, FRotator& Rot, float& Fov, float& Sharp) const;
	static constexpr float kSensor = 60.f;        // how far out of focus the stage behind is (the lens's film, mm)

private:
	int32 Winner = -1;
	float Time = 0.f;
	float Sunk = 0.f;                // how far into the dark the picture went before it
	bool bOutOfDark = false;         // it comes out of that dark
	bool bGoesOn = false;            // it comes out of a film's last picture:
	float Owed = 0.f;                // ... fight frames of the winner's blend still to be made
	FVector Hips = FVector::ZeroVector;   // ... where its hips are as it straightens up
	double Raised = 0.0;             // ... and how far off the floor the film had it
	FVector Wanted(const ASDFighterActor& Body) const;   // what it is to look at
	void ComeOutOf(ASDFighterActor& Body, float At, float DeltaSeconds);
	FString Pose;
	float PoseFrom = kPoseFrom, PoseTo = kPoseTo;
	float Lamps = 1.f;
	FSDFaceLight Light;
	bool bLight = false;             // ... is made
	FVector Aim = FVector::ZeroVector;

	static constexpr double kFrom = 0.72;         // how close the camera is as it begins (FSDHeroShot::Frame) ...
	static constexpr float kCreep = 5.f;          // ... and the seconds it takes to come all the way
	static constexpr double kAbove = 7.0;         // cm it looks higher than the opening does: the whole head, with some air over it
	static constexpr double kUnderHead = 13.0;    // ... but no lower than this under the head's bone: a tall one, or one with horns, has air too
	static constexpr double kAside = 10.5;        // degrees it looks past the fighter: it stands on its own side
	// the pose: the part of its taunt the opening ends on (seconds of the clip; another part or clip: showcase.json winFrom, winTo, win),
	// to and fro in so long, like a slow breath
	static constexpr float kPoseFrom = 0.9f, kPoseTo = 1.4f;
	static constexpr float kBreath = 9.f;
	void Fade(float Dark) const;
	static constexpr float kCome = 1.7f;          // out of a film: seconds until the picture is its own ...
	static constexpr int32 kStraighten = 54;      // ... and fight frames until the winner stands as it will
	static constexpr float kFadeIn = 0.45f;       // out of the dark: seconds until all of the picture is there ...
	static constexpr float kRimBy = 0.7f, kKeyFrom = 0.4f, kKeyBy = 1.6f;   // ... and its lights
	double In() const { return FMath::Lerp(kFrom, 1.0, 1.0 - FMath::Square(1.0 - FMath::Clamp(double(Time) / kCreep, 0.0, 1.0))); }
};
