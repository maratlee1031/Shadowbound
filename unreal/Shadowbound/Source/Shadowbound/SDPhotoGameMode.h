#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SDFaceLight.h"
#include "SDPhotoGameMode.generated.h"

class ACameraActor;
class ASDShowcaseFighter;
struct FSDCharacterInfo;

// Reference pictures, taken by themselves into Saved/Shots, then the game quits. Not a screen of the game: start it with
//   /Game/SD/Maps/Select?game=/Script/Shadowbound.SDPhotoGameMode
//   -sdphoto=oni,knight     each character in a plain grey studio, its weapon in its hand: front, left, right, back,
//                           close up, and in its fighting stance (<id>_1_front.png, ...). In its calm idle, or (oni:Clip) held in that clip's first pose
//   -sdphotoplace=dojo      (in place of the characters) a place to fight in as a fight has it: from the fight's own
//                           camera, then all round from the middle of the stage (<place>_1.png, ...)
//   -sdphotopair="oni|Clip|-60;twinblast|Clip|60" -sdphototimes=0.5,0.8 -sdphotocam="x,y,z,pitch,yaw,fov;..."
//                           two characters on the stage, each held in its clip (that many seconds in) at that x, the
//                           left one facing right and the other left
//                           (a fourth word: always that many seconds in, whatever the time): from every camera at every time (pair_1.png, ...)
UCLASS()
class ASDPhotoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASDPhotoGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	// one picture: whose (an index into Sitters, -1: the place), turned how far, or from where
	struct FShot
	{
		FString Name;
		int32 Sitter = -1;
		float Turn = 0.f;
		bool bCloseUp = false;
		bool bPortrait = false;
		float Raise = 0.f, Key = 1.f;   // (a portrait: cm up, times the light)
		FString Stance;   // in this clip's first pose, side-on as in a fight (empty: as it stood)
		FVector At = FVector::ZeroVector;
		FRotator Look = FRotator::ZeroRotator;
		float Fov = 40.f;
		float Moment = -1.f;   // the pair's clips this many seconds in (under 0: no pair)
	};

	void BuildStudio();
	void AddCharacter(const FString& Entry);
	// -sdportraits=a,b:-20,c:20:12:4:0.6,..: each one's head, turned that far to the picture's right, for the select screen's
	// tiles; and if a mask or a hat asks for it, how wide the picture is (degrees), how far up (cm) and how strong the light
	void AddPortraits(const FString& List);
	void SetUpPortrait(ASDShowcaseFighter& Fighter, const FShot& Shot);
	void AddPlace(const FString& Id);
	void AddPair(const FString& Pair);
	void SetUp(const FShot& Shot);
	// the yaw its chest faces, as it stands now (its stance stands more or less side-on)
	static double ChestYaw(const ASDShowcaseFighter& Fighter);

	TArray<FShot> Shots;
	int32 Current = -1;
	float Waited = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> Sitters;
	TArray<FString> PairClips;   // (the pair) each one's clip ...
	TArray<float> PairHeld;      // ... and the moment it is always held at (under 0: the picture's own)
	TArray<double> Fronts;   // each one's own turn that has its chest to the camera
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	FSDFaceLight PortraitLight;
};
