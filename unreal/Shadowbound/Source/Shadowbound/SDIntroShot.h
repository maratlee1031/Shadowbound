#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDIntroShot.generated.h"

class ACameraActor;
class APlayerCameraManager;
class USpotLightComponent;

// The round's opening shot (ISDFightHost::PlayIntroShot). Three ways to show the two fighters (-sdintro=faces|silhouette|versus):
// - Faces: each face filling the picture in turn (the times below)
// - Silhouette (the default): each fighter in turn, from the knees up, a black figure against its name with
//   only a red and a cold edge light behind it (as the press screen's host), its back to us all through;
//   standing at ease, quite still; each shot comes up out of black and goes down to black, and it ends on black
// - Versus: the two together, front on, both names behind them, coming out of the dark together
// Only the match's first round has the shot, before its ROUND (USDRoundManager). After each ROUND
// a short shot brings the fight's view up out of black.
// While it plays it frames the camera's picture (USDFightCamera asks it, Frame) and fades it to and from black.
UCLASS()
class USDIntroShot : public USDFightPart
{
	GENERATED_BODY()

public:
	enum class EStyle : uint8 { Faces, Silhouette, Versus };

	// the fighters' bodies, and the style from the command line (-sdintro=)
	void Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters);
	// starts the shot (false stops it); its lights go on Camera; LeftId, RightId: the two characters (their poses)
	void Play(bool bPlay, ACameraActor* Camera, const FString& LeftId, const FString& RightId);
	void Cut() { bIntro = false; }   // gone at once (the closing shot takes over)
	// the picture black (true) whatever the shots do, until let go (the stage getting ready behind it)
	void HoldBlack(bool bHold) { bHoldBlack = bHold; }
	bool IsOn() const { return bIntro; }
	// the shot is still on the faces (not yet pulling out to the fight)
	bool IsOnFaces() const { return bIntro && !bIntroShort && IntroTime < FeatureEnd(); }
	// whose face (or body) the shot is holding on (0 or 1; 2: both; -1: neither), and for how long more
	int32 GetFace(float& SecondsLeft) const;

	// the fighters' poses and the lights this frame
	void Advance(float DeltaSeconds);
	// while it plays, the shot instead of the fight's view (Loc, Rot, Fov); A, B: where the two stand
	void Frame(double A, double B, FVector& Loc, FRotator& Rot, float& Fov);
	// the fades to and from black
	void UpdateFade(APlayerCameraManager* View);

private:
	float FeatureEnd() const;   // when the shot leaves the fighters (IsOnFaces)
	float Length() const;       // when it is back on the fight's view
	float Dark() const;         // how far the picture is faded to black now (0 .. 1)
	// fighter Index from the knees up, from in front and a little round to our side, low, with a lens of Lens degrees
	void BodyView(int32 Index, float Lens, FVector& Loc, FVector& Look) const;
	// on fighter Index's face, from a little to our side of straight in front: where the camera stands, where it looks
	void FaceView(int32 Index, FVector& Loc, FVector& Look) const;

	EStyle IntroStyle = EStyle::Silhouette;
	bool bIntro = false;
	float IntroTime = 0.f;
	bool bIntroShort = false;        // this round's shot is only the fight's view coming up out of black
	int32 IntroShots = 0;            // shots played this match
	bool bIntroHid = false;          // (Silhouette) the one not on screen is hidden
	bool bIntroFaded = false;        // the picture was faded this frame (the fade is let go once)
	bool bHoldBlack = false;         // HoldBlack
	static constexpr float kSilOne = 3.8f;     // Silhouette: seconds on each fighter ...
	static constexpr float kSilFadeIn = 0.9f;  // ... coming up out of black over the first of them ...
	static constexpr float kSilFadeOut = 1.2f; // ... and slowly down to black over the last
	static constexpr double kSilBackYaw = 230.0;   // degrees it is turned from its fighting side: its back to the camera
	static constexpr float kSilRed = 340.f;    // cd: its edge lights, red on one side ...
	static constexpr float kSilCold = 190.f;   // ... cold on the other
	static constexpr float kSilBlack = 0.2f;   // then black a moment longer (the ROUND's dark comes on under it)
	static constexpr float kSilOut = 1.1f;     // the fight's view coming up out of black (bIntroShort)
	static constexpr float kVsHold = 3.6f;     // Versus: seconds on the two ...
	static constexpr float kVsLit = 1.0f;      // ... black until this far in, lit by kVsLitBy
	static constexpr float kVsLitBy = 2.0f;
	static constexpr float kVsOut = 1.2f;      // then out to the fight's view
	// the Faces shot, in seconds from its start: on the left face until
	// kIntroFaceA, across to the right face by kIntroMoveEnd, on it until kIntroFaceOut, out by kIntroEnd
	static constexpr float kIntroFaceA = 5.f;      // (on a face long enough for its light's slow sweep)
	static constexpr float kIntroMoveEnd = 6.7f;   // (the switch to the other face: slow away, a rush across, slow onto it)
	static constexpr float kIntroFaceOut = 11.7f;
	static constexpr float kIntroEnd = 13.1f;
	static constexpr double kFaceDistance = 112.0;   // cm from the camera to a face: it fills the picture
	// each one's pose for its face: a moment of its taunt (data/showcase.json) with the face clear, held still
	static constexpr float kIntroPoseAt = 2.3f;
	FString IntroPose[2];
	FString IntroIdle[2];   // (Silhouette) each one's calm idle, played with its back to us
	// each one breathing meanwhile: cm its body is raised this frame (the shot keeps still all the same)
	float IntroBreath[2] = {0.f, 0.f};
	// each face's one light, from the right of the picture as its shot sees it
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> FaceLights;
	// a cold light behind each fighter, for the edge of its silhouette (Silhouette, Versus)
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> RimLights;
};
