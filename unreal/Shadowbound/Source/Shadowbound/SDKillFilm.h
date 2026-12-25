#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "SDClearView.h"
#include "SDFaceLight.h"

class APointLight;
class ASDCutHead;
class ASDFighterActor;
class UCameraComponent;

// An execution filmed as a film is: shot after shot, each with its own place, lens, focus and speed (slow motion),
// all from data/films.json by the killer's clip. A shot runs from one moment of that clip to the next shot's, so the
// cuts stay on the action whatever the speeds. The camera is held in a hand: it never stands quite still, and every
// blow knocks it. The last shot stays up, still creeping in, until the film is stopped. USDFightCamera plays it.
// Its last shots can be "staged" instead: each lasts its own time ("hold"), and both bodies stand and move as the shot
// says; the fight's own execution runs on unseen underneath and ends with the film.
class FSDKillFilm
{
public:
	// the film for this clip, from its first shot (a clip with none: the film called "default"); false (and off)
	// when there is none at all
	// bKeepHead: the victim is still needed (a story fight that cannot be won), and its body stays whole
	bool Start(const FString& Clip, bool bKeepHead = false);
	void Stop();
	// a blow: the picture is thrown about and jumps in (1: the last one)
	void Knock(float Strength);
	bool IsOn() const { return Shots.Num() > 0; }
	// its opening shots: the fight stands still, the execution has not begun
	bool IsWaiting() const { return IsOn() && !Now().bStaged && Waited < Now().Hold; }
	// the moment the head falls has come (HasFall: there is one in this film)
	bool HasFall() const { return IsOn() && FallsAt >= 0.0; }
	bool HasFallen() const { return HasFall() && Beat() >= FallsAt; }
	bool IsStaged() const { return IsOn() && Now().bStaged; }
	// staged: what this one of the two does now
	const FString& PoseOf(bool bKiller) const { return bKiller ? Now().Pose : Now().VictimPose; }
	double PoseTimeOf(bool bKiller) const;
	// how much stronger a staged film's own lights are on this stage (ISDFightHost::StageLamps)
	void SetLamps(float Strength) { LampStrength = Strength; }
	// how much brighter its whole picture is made on this stage (FSDPlace::FilmLift)
	void SetLift(float By) { Lift = FMath::Max(0.1f, By); }
	double Elapsed() const { return Time; }
	// lit by its own hard lights in the dark: a white picture on a blow would only glare there
	bool IsDark() const { return IsOn() && Now().Key > 0.0; }
	// what the killer does in this one (a clip of its own, and the moment of it); empty: it stands ready
	const FString& Pose() const { return Now().Pose; }
	double PoseTime() const;
	// what is to be heard since it was last asked (the film's "sounds": a sound's name and the second of the film it comes at)
	TArray<FString> TakeSounds();
	// how fast the fight plays now
	double Speed() const;
	// one rendered frame: ClipTime is the killer's, in the fight
	void Advance(float DeltaSeconds, double ClipTime);
	// where the camera is now. Side: the way the killer faces (+1 or -1)
	void View(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, float DeltaSeconds, FVector& Loc, FRotator& Rot);
	// the camera's lens as this shot has it, and the film's wide picture and look; Undress: all as before
	void Dress(UCameraComponent& Camera) const;
	static void Undress(UCameraComponent& Camera);

private:
	// a number that goes from one value to another over its shot ("far": 200, or [200, 150])
	struct FRange
	{
		double From = 0.0, To = 0.0;
		double At(double U) const { return FMath::Lerp(From, To, U); }
	};
	struct FShot
	{
		double Starts = 0.0;         // the clip's time it begins at
		double Hold = 0.0;           // seconds it stands at that moment (an opening shot, before the move begins)
		// while it stands: the killer's clip ("pose"), from this moment ("pose_from"), this fast ("pose_rate")
		FString Pose;
		double PoseFrom = 0.0;
		FRange PoseRate{1.0, 1.0};
		FRange Speed{1.0, 1.0};
		// what it looks at: a bone of the killer's, of the victim's, or the middle of the two, so far (cm) above it. On
		// the two, the camera stands back as far as it takes to have both in the picture (their heads and hips)
		FString Who, Bone;
		FRange Up;
		// from where: 0: from the side, as the fight; 90: from behind the killer; -90: from behind the victim
		FRange Yaw, Pitch;           // degrees (pitch over 0: looking up)
		FRange Far{300.0, 300.0};    // cm
		FRange Along;                // cm the picture's middle is moved the killer's way ...
		FRange Aside;                // ... and to the picture's own right (what it looks at stands in the left, whoever it is)
		FRange Fov{35.0, 35.0};
		bool bSnap = false;          // the camera goes most of its way at once, then hardly moves (else: evenly)
		double Roll = 0.0;
		double Blur = 1.0;           // how much is out of focus before and behind what it looks at (0: all sharp)
		double Light = 0.0;          // a cold light of its own beside the camera, on the one it films (candelas)
		// lit by hard lights of its own, each fighter from the side: candelas, and of the pale edge behind; which side
		// (+1 / -1); and what is left of the stage's own light (1: all)
		double Key = 0.0, Rim = 0.0, LitFrom = 1.0;
		FRange Stage{1.0, 1.0};
		double Low = 90.0;           // cm: the camera goes no lower (over the temple garden's stone border)
		FString Focus;               // "killer" / "victim": sharp on that one instead
		// staged: the victim's clip as the killer's; where each stands (cm from the middle, the killer's way)
		bool bStaged = false;
		FString VictimPose;
		double VictimFrom = 0.0;
		FRange VictimRate{1.0, 1.0};
		FRange KillerAt{-250.0, -250.0}, VictimAt{250.0, 250.0};
		bool bKeep = false;          // the same camera goes on: no cut, the focus travels
		bool bBust = false;          // on the two: from the belly up is enough, so the camera may stand nearer
	};
	const FShot& Now() const { return Shots[Current]; }
	double Progress() const;   // 0..1 through the shot ...
	double Moved() const;      // ... and through the camera's own way

	void StageBodies(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side);
	// the time a cut head goes by: the clip's, and from the first staged shot on so many seconds more
	double Beat() const { return Now().bStaged ? StagedAt + StagedFor : Clock; }
	double StagedAt = 0.0, StagedFor = 0.0;

	float LampStrength = 1.f;
	float Lift = 1.f;
	double Whole = 0.0;          // seconds all its staged shots run
	void Light(ASDFighterActor& Killer, ASDFighterActor& Victim);
	void CutHead(ASDFighterActor& Victim, double Side, double Seconds);

	FSDFaceLight Lights[2];       // the killer's, the victim's
	TWeakObjectPtr<AActor> Lamps; // what they hang on
	TWeakObjectPtr<AActor> Reached[2];
	TWeakObjectPtr<ASDCutHead> Head;
	FSDClearView Clear;   // what of the place stands before the camera
	bool bCleared = false;
	double FallsAt = -1.0;
	double HeadCut = -1.0, HeadFalls = -1.0;   // the clip's times (below 0: no head is cut)
	FVector HeadFlies = FVector::ZeroVector;   // cm/s (nothing: it slides off the neck by itself)
	double LiftFrom = 0.0, LiftTo = -1.0, LiftBy = 0.0;   // the killer raised so far (cm) between these times: the blade at the neck
	double Colour = 1.0;          // how much of the colours is left
	double HeadClock = 0.0;
	TArray<FShot> Shots;
	TArray<TPair<double, FString>> Sounds;   // still to come
	double Ends = 0.0;         // the clip's time the last shot is through at
	int32 Current = 0;
	int32 Seen = -1;           // the shot the last picture was of
	double Waited = 0.0;       // seconds the shot up now has stood still
	double Clock = 0.0;        // the clip's time, moving on between two fight frames too
	FVector Aim = FVector::ZeroVector;
	double Back = 0.0;         // cm from what it looks at to the camera
	FRotator Turned = FRotator::ZeroRotator;   // which way it looks, but for the hand's sway
	TWeakObjectPtr<APointLight> Lamp;
	double FocusAway = 300.0;  // cm to what is sharp
	float Shake = 0.f;         // what is left of the last blow
	double Time = 0.0;         // seconds the film has run (not slowed) ...
	double Over = 0.0;         // ... and since its last shot was through
};
