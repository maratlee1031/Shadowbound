#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDVictoryShot.generated.h"

class ACameraActor;
class USpotLightComponent;

// The match's end (ISDFightHost::PlayVictoryShot), MK1's: the winner alone, in its stance a moment
// (kVictoryLead), then playing its victory clip (data/kombat.json "victory") until, near its last pose
// (VictoryHold), the clip slows almost to a stop. The camera cuts in close on its waist and pulls out to
// the whole body, low, looking a little up, swinging slowly round in front of it; its own lights: a warm
// key from our side and two edges from behind, one red, one cold. While it plays it has the camera.
UCLASS()
class USDVictoryShot : public USDFightPart
{
	GENERATED_BODY()

public:
	// starts the shot on Winner (0 or 1; -1 stops it); its lights go on Camera; LeftId, RightId: the two
	// characters (for the taunt when it has no victory clip). True when it is on
	bool Play(int32 Winner, ACameraActor* Camera, const FString& LeftId, const FString& RightId);
	bool IsOn() const { return bVictory; }
	// the winner has come to its last pose: the moment for "<NAME> WINS"
	bool IsPosed() const;
	// the winner's pose this frame
	void Advance(float DeltaSeconds);
	// the camera and the lights round the winner
	void UpdateCamera(float DeltaSeconds, ACameraActor* Camera);

private:
	bool IsLeadIn() const { return bVictory && !VictoryStance.IsEmpty() && VictoryTime < kVictoryLead; }

	bool bVictory = false;
	int32 VictoryWho = 0;
	float VictoryTime = 0.f;          // seconds since the cut to it
	FString VictoryClip;
	FString VictoryStance;            // its stance's clip, for the lead in (none: straight into the clip)
	double VictoryClipTime = 0.0;     // where in its clip the winner is
	double VictoryHold = 0.0;         // the clip's time of the last pose
	FVector VictoryLook = FVector::ZeroVector;   // the body's middle, followed smoothly by the camera
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> VictoryLights;
	static constexpr float kVictoryLead = 1.5f;       // seconds in its stance first, while the camera pulls out
	static constexpr int32 kVictoryBlend = 8;         // rendered frames from the stance into the clip
	static constexpr double kVictorySlowFrom = 0.35;  // clip seconds before the last pose that it starts slowing ...
	static constexpr double kVictoryCrawl = 0.04;     // ... down to this speed
	static constexpr double kVictoryPlateBefore = 0.15;   // clip seconds before it that it counts as posed (the plate comes on)
	static constexpr float kVictoryPullOut = 1.8f;    // seconds the camera takes from the waist to the whole body
	static constexpr double kVictoryNear = 150.0;     // cm from the body: the cut in
	static constexpr double kVictoryFar = 430.0;      // ... once out
	static constexpr float kVictoryFov = 42.f;
	static constexpr float kVictoryKey = 70.f;        // cd: its lights
	static constexpr float kVictoryRed = 380.f;
	static constexpr float kVictoryCold = 220.f;
};
