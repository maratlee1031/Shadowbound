#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "SDClearView.h"
#include "SDFaceLight.h"
#include "SDFilmFx.h"
#include "SDSeeThrough.h"

class APointLight;
class ASDCutBody;
class ASDCutHead;
class ASDFighterActor;
class ASDGoreBits;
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
	// who the two are: each is edged in its own colour (data/showcase.json)
	void SetFighters(const FString& Killer, const FString& Victim) { Ids[0] = Killer; Ids[1] = Victim; }
	double Elapsed() const { return Time; }
	// lit by its own hard lights in the dark: a white picture on a blow would only glare there
	bool IsDark() const { return IsOn() && Now().Key > 0.0; }
	// what the killer does in this one (a clip of its own, and the moment of it); empty: it stands ready
	const FString& Pose() const { return Now().Pose; }
	double PoseTime() const;
	// what is to be heard since it was last asked (the film's "sounds": a sound's name and the second of the film it comes at)
	TArray<FString> TakeSounds();
	// it says itself when the last blow lands (the sound "last_blow"): what is seen of it is staged, and the fight under it
	// has it at another time
	bool HasOwnBlow() const { return bOwnBlow; }
	// how fast the fight plays now
	double Speed() const;
	// the two stand where the fight has them: whoever is on a blade is brought onto it (before anything looks for their
	// bones: the blood, the camera)
	void Hold(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, double ClipTime);
	// one rendered frame: ClipTime is the killer's, in the fight
	void Advance(float DeltaSeconds, double ClipTime);
	// where the camera is now. Side: the way the killer faces (+1 or -1)
	void View(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, float DeltaSeconds, FVector& Loc, FRotator& Rot);
	// its last picture goes on into the winner's (USDWinShot): only what it has left behind is still its own (the blood that
	// flies, the pieces, what stands before the camera), and its lights go down (Left: 1 .. 0)
	void Leave(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, float DeltaSeconds, double Left, const FVector& Loc, const FRotator& Rot, const FVector& Look, float Fov);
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
		// staged: the victim's bone ("through_bone") is on the killer's right arm, its hand so many cm out behind it ("through");
		// and then: it stays where that left it ("stays"), and sinks back onto its feet
		bool bThrough = false, bStays = false;
		FRange Through;
		FString ThroughBone;
		// ... and then ("draw"): the arm comes out again, so many cm straight back the way it went in. Its owner stands still
		bool bDraws = false;
		FRange Draw;
		// the one whose arm it is stands so many cm back from it, and so many degrees straighter: neither its head nor its
		// breast is in the other's (its shoulder is hidden behind them, so nobody sees that the arm is longer for it)
		double Back = 0.0, Lean = 0.0;
		bool bKeep = false;          // the same camera goes on: no cut, the focus travels
		double Glide = 0.0;          // how softly it goes on to what this shot looks at (1/s; 0: at once)
		// lit as the winner is shown (FSDHeroShot): half of a face lit from the far side of the camera, the other half dark
		// and edged in its own colour, wherever the camera goes; the stage as dark as there
		bool bHero = false;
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
	void Light(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side, double Left = 1.0);
	void ReadHolds(const class FJsonObject& Film, const FString& Clip);   // its pins and reaches
	void CutHead(ASDFighterActor& Victim, double Side, double Seconds);
	void CutBody(ASDFighterActor& Victim, double Side, double Seconds);
	void MakeHole(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side);
	// what has burst before them is all over the killer ("stain": when, which bone, cm before it and above it, how wide and how
	// high to either side, how far down it runs)
	void Stain(ASDFighterActor& Killer);
	double StainAt = -1.0;
	FName StainBone;
	FVector2D StainOff = FVector2D::ZeroVector;
	FVector StainSize = FVector::ZeroVector;
	bool bOwnBlow = false;
	double HoleAt = -1.0, HoleSize = 8.0;      // a fist goes through a body ("hole": when, its half width in cm, the bone it is at)
	FName HoleBone;
	FVector Stood = FVector::ZeroVector;       // where the arm that is through it holds the victim
	FName Fist;                                // ... which hand that is
	FTransform ArmWas[3];                      // ... where it all was when it began to come out ("draw"), and the hole then
	FVector FistWas = FVector::ZeroVector;   // ... and the middle of its fist
	FVector HoleWas = FVector::ZeroVector;
	TWeakObjectPtr<ASDFighterActor> Draws;     // ... and who draws it (nobody: not yet, or over)
	double Raised = 0.0;                       // ... and how far off the floor its owner stands for it
	// A blade and the body it is in belong together, whatever the clips of the two have them do: between two moments of the
	// clip the victim is moved so that its bone is on the blade, so far along it ("at": [[time, 0 the hilt .. 1 the tip], ..])
	struct FPin
	{
		double From = 0.0, To = 0.0, In = 0.1, Out = 0.1;   // (coming on before From, letting go after To)
		FName Bone;
		FString Blade;                 // "r", "l": in this hand; empty: the middle of all
		TArray<FVector2D> At;
		FVector By = FVector::ZeroVector;   // cm besides (on, to its right, up); without "at" only this
		bool bFlat = false;            // only along the floor
	};
	void Pin(ASDFighterActor& Killer, ASDFighterActor& Victim, double Side);
	TArray<FPin> Pins;
	FVector Shifted = FVector::ZeroVector, ShiftedTo = FVector::ZeroVector;   // how far the victim stands off its own place
	FString Ids[2];

	FSDFaceLight Lights[2];       // the killer's, the victim's
	TWeakObjectPtr<AActor> Lamps; // what they hang on
	TWeakObjectPtr<AActor> Reached[2];
	TWeakObjectPtr<ASDCutHead> Head;
	TWeakObjectPtr<ASDCutBody> Halves;
	FVector Mouth = FVector::ZeroVector;       // the middle of the hole, to its bone (a shot can look at it: "bone": "hole")
	TWeakObjectPtr<ASDGoreBits> Torn;          // the pieces out of a hole
	double BodyCut = -1.0;                     // the clip's time it is cut through the waist (below 0: it is not)
	FVector BodyParts = FVector(-60.0, 14.0, 24.0);   // its legs then: cm on, cm towards the camera, degrees round
	double HeadBursts = -1.0;                  // ... the head is crushed, or bursts
	FVector BurstWay = FVector(260.0, 60.0, 320.0);   // cm/s: on, towards the camera, up
	FSDFilmFx Fx;         // the simulated blood it plays
	FSDClearView Clear;   // what of the place stands before the camera
	FSDSeeThrough Through;   // ... and behind a body with a hole in it
	bool bCleared = false;
	double FallsAt = -1.0;
	double HeadCut = -1.0, HeadFalls = -1.0;   // the clip's times (below 0: no head is cut)
	FVector HeadFlies = FVector::ZeroVector;   // cm/s (nothing: it slides off the neck by itself)
	double LiftFrom = 0.0, LiftTo = -1.0, LiftBy = 0.0;   // the killer raised so far (cm) between these times: the blade at the neck
	double Colour = 1.0;          // how much of the colours is left
	// the blow that ends it: the picture is burnt out white for a moment ("flash": the clip's time of it)
	double FlashAt = -1.0;
	float Flash = 0.f;            // what is left of that
	double HeadClock = 0.0;
	TArray<FShot> Shots;
	// still to come: seconds into the film ("at"), or a moment of the clip however slowly it is shown ("beat")
	struct FHeard
	{
		double At = 0.0;
		bool bBeat = false;
		FString Play;
	};
	TArray<FHeard> Sounds;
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
