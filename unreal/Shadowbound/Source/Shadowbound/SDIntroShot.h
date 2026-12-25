#pragma once

#include "CoreMinimal.h"
#include "SDFaceLight.h"
#include "SDFightPart.h"
#include "SDIntroShot.generated.h"

class ACameraActor;
class APlayerCameraManager;
class ASDSparks;

// The round's opening shot (ISDFightHost::PlayIntroShot).
// The match's first: as MK1 does it, on the fight's own stage and never still: each fighter in turn has a moment to
// itself (its taunt: a blade drawn, a stance taken) while the camera comes in and round it, low; then the two run at each
// other, their blows meet in the middle, the picture all but stops on it, and they are thrown apart to their marks as
// the camera draws back to the fight's view. Any other round's only brings the fight's view up out of black.
// While it plays it frames the camera's picture (USDFightCamera asks it, Frame) and fades it to and from black.
UCLASS()
class USDIntroShot : public USDFightPart
{
	GENERATED_BODY()

public:
	void Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters);
	// how lit the stage behind the two is meanwhile (times its colour)
	float StageLight() const;
	// starts the shot (false stops it); its lights go on Camera; LeftId, RightId: the two characters (their taunts)
	// InLamps: how much stronger they are on this stage
	void Play(bool bPlay, ACameraActor* Camera, const FString& LeftId, const FString& RightId, float InLamps);
	// the picture black (true) whatever the shots do, until let go (the stage getting ready behind it)
	void HoldBlack(bool bHold) { bHoldBlack = bHold; }
	// the two have been seen already (a story fight's talk): the first round begins as any later one
	void SkipMeeting() { bShown = true; }
	bool IsOn() const { return bIntro; }
	// whose moment it is (0 or 1; -1: nobody's), and for how long more
	int32 GetFace(float& SecondsLeft) const;

	// the fighters' poses and the lights this frame
	void Advance(float DeltaSeconds);
	// while it plays, the shot instead of the fight's view (Loc, Rot, Fov)
	void Frame(FVector& Loc, FRotator& Rot, float& Fov);
	// the fades to and from black
	void UpdateFade(APlayerCameraManager* View);

private:
	float Length() const { return bShort ? kOutOfBlack : 2.f * kEach + kClash; }
	float Dark() const;         // how far the picture is faded to black now (0 .. 1)
	int32 Who() const { return !bIntro || bShort ? -1 : IntroTime < kEach ? 0 : IntroTime < 2.f * kEach ? 1 : -1; }
	// seconds into the clash (under 0: not yet), and the same with the picture all but stopping as the blows meet
	float ClashTime() const { return bIntro && !bShort ? IntroTime - 2.f * kEach : -1.f; }
	static float Slowed(float T);
	void PoseClash(float T);
	void FrameClash(float T, FVector& Loc, FRotator& Rot, float& Fov);
	// everybody as the fight has them
	void PutBack();

	bool bIntro = false;
	float IntroTime = 0.f;
	bool bShort = false;             // only the fight's view coming up out of black
	bool bShown = false;             // the two have had their moments this match
	bool bPosed = false;             // the fighters are the shot's, not yet put back
	bool bFaded = false;             // the picture was faded (the fade is let go once)
	bool bHoldBlack = false;
	FString Ids[2];
	FString Taunt[2];
	FString Blow[2];                 // the clash: each one's blow, and the second of its clip it lands at
	float BlowAt[2] = {0.f, 0.f};
	FVector Mark[2];                 // where each stands as the round begins
	float Lamps = 1.f;
	bool bLights = false;            // ... are made
	TWeakObjectPtr<ASDSparks> Sparks;
	bool bMet = false;               // the blows have met
	FVector Aim = FVector::ZeroVector;   // what the camera looks at, following the body softly
	int32 Aimed = -1;                    // ... and whose body that is

	static constexpr float kEach = 1.45f;         // seconds a fighter
	static constexpr float kFromBlack = 0.3f;    // the first one comes up out of black
	static constexpr float kOutOfBlack = 0.6f;
	// the clash
	static constexpr float kClash = 1.55f;        // all of it, seconds
	static constexpr float kMeet = 0.42f;         // the blows meet
	static constexpr float kStill = 0.42f;       // ... and the picture all but stands still so long
	static constexpr float kStillPace = 0.06f;
	static constexpr float kThrown = 0.5f;       // sliding back to their marks
	static constexpr double kRunFrom = 215.0;    // cm from the middle they start running at ...
	static constexpr double kReach = 88.0;       // ... and stand at as the blows meet

	FSDFaceLight Lights[2];
};
