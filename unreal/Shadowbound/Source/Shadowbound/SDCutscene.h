#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDCoreIncludes.h"
#include "SDFaceLight.h"
#include "SDGameInstance.h"
#include "SDPreload.h"
#include "SDScreenWidget.h"
#include "SDCutscene.generated.h"

class ACameraActor;
class ASDBlood;
class ASDCutHead;
class ASDShowcaseFighter;
class UStaticMeshComponent;
class USpotLightComponent;
class UMaterialInstanceDynamic;
class UBorder;
class UTextBlock;

// What lies over a film's picture: the cinema's black bars, the words under the picture, black, the big title
UCLASS()
class USDCutsceneWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// Who: the speaker's name, small above it (or nobody's)
	void SetWords(const FString& Who, const FString& Line, float Shown);
	void SetBlack(float Alpha);
	// Shown: 0..1; Time: seconds it has been up (it grows very slowly)
	void SetTitle(const FString& Line, float Shown, float Time);
	void SetLoading(bool bLoading);
	// somebody's name and who they are (FilmCard). Shown: 0..1
	void SetCard(const FString& Name, const FString& Role, sd::story::FilmCard::Place Place, float Shown);
	// what the player is to do: the button as it is called on what they hold, a word for it, how far they are (0..1).
	// bRest: the button is to be left alone; bAgain: pressed again and again (it beats). An empty Button: nothing
	void SetTask(const FString& Button, const FString& Word = FString(), float Filled = 0.f, bool bRest = false, bool bAgain = false);
	// gone at once (the picture changes)
	void EndTask() { bTask = false; TaskShown = 0.f; }
	// it was pressed just now
	void PressTask() { TaskPress = 1.f; }

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	static constexpr float kTaskBeats = 3.2f;   // so often a second a button to be pressed again and again grows and shrinks
	static constexpr double kBar = 132.0;   // a picture 2.35 times as wide as it is high

	FString Title;
	float TitleShown = 0.f, TitleTime = 0.f;
	void DrawTask(const struct FSDHudCanvas& Canvas) const;
	void DrawCard(const struct FSDHudCanvas& Canvas) const;
	FString CardName, CardRole;
	sd::story::FilmCard::Place CardPlace = sd::story::FilmCard::Place::Left;
	float CardShown = 0.f;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	FString TaskButton, TaskWord;
	bool bTask = false, bTaskRest = false, bTaskAgain = false;
	float TaskFilled = 0.f, TaskShown = 0.f, TaskPress = 0.f, TaskBeat = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Black;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Words;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Speaker;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Waiting;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Hint;
};

// Plays one of the story's films (data/cutscenes.json, sd::story::Cutscene) with the fighters' own models, in the place
// behind the menus: it takes the camera over while it plays. Everybody in it is made and drawn once behind the black before
// it begins. Like a real film: one lens wide open, so only who the shot is about is sharp; a light from the far side of the
// face and one from behind (FSDFaceLight).
UCLASS()
class ASDCutscene : public AActor
{
	GENERATED_BODY()

public:
	ASDCutscene();
	// nullptr: there is no such film. Centre: the middle of the stage, on its floor; Exposure: the f-number its place is
	// exposed for
	static ASDCutscene* Play(UWorld* World, const FString& Name, const FVector& Centre, ACameraActor* Camera, float Exposure, float LampStrength = 1.f);
	// what a film shows, to be read before (FSDPreload), or packaged
	static void WantAll(FSDPreload& Into, const FString& Name, const TArray<FSDCharacterInfo>& Roster);
	static TArray<FString> Names();
	bool IsDone() const { return bDone; }
	// made ready out of sight, and then started at once (called right after Play)
	void Hold();
	bool IsReady() const { return bMade; }
	void Go();
	// the sound file of a recorded line (data/voices.json; empty: there is none)
	static FString VoiceFile(const FString& Line);
	// back: past all of it
	void OnMenuInput(ESDMenuInput Input);
	void Close();
	virtual void Tick(float DeltaSeconds) override;

private:
	static const sd::story::VoiceBook& Voices();
	static const std::map<std::string, sd::story::Cutscene>& Films();
	// what is said now: heard, and on the speaker's face
	void Speak(const sd::story::Cutscene::Saying& Said);
	// what the player does in this shot, which goes on as far as they have brought it
	void Work(float DeltaSeconds);
	// whose way through their clip is written down beat by beat (FilmActor::beats)
	void Act(float Into);
	// heads that are cut off in this shot, and the blood
	void Cut(float Into, float DeltaSeconds);
	void EndCut();
	void MakeCast();
	void HideCast();
	UStaticMeshComponent* Put(const sd::story::FilmThing& Thing);
	void MakeLamps();
	void Begin(int32 To);
	// where everybody is and how the lights are, `Into` seconds into the shot
	void Stage(float Into);
	void Look(float Into, float DeltaSeconds);
	ASDShowcaseFighter* Actor(int32 InShot) const;
	FVector HeadOf(int32 InShot) const;
	FVector Followed(const sd::story::FilmCamera& C) const;
	void TakePictures();
	// (testing: where in the picture the heads of the cast are, noted shot by shot)
	void CheckFrame(float Fov);

	static constexpr int32 kMost = 6;        // in one shot
	static constexpr int32 kLamps = 2;
	static constexpr float kMusicFade = 1.6f;   // seconds the music takes to its new loudness
	static constexpr float kStepBack = 0.5f;    // how much is left of it while somebody speaks ...
	static constexpr float kStepFade = 0.35f;   // ... within so many seconds
	static constexpr float kFollow = 14.f;   // 1/s: how fast the camera comes after one it follows
	static constexpr float kSensor = 36.f;   // mm: full frame
	static constexpr float kStop = 2.8f;     // the f-number of a blur of 1
	static constexpr float kRack = 0.7f;     // seconds the sharpness goes over from one to another

	const sd::story::Cutscene* Film = nullptr;
	FSDPreload Preload;
	TArray<FSDCharacterInfo> Roster;
	FVector Centre = FVector::ZeroVector;
	float Exposure = 2.8f;
	float LampStrength = 1.f;   // how much stronger the film's own lights must be here to look the same (FSDPlace::Lamps)
	bool bMade = false, bDone = false;
	bool bHeld = false;
	bool bWarming = false;   // the whole cast is there, behind the black of the first shot
	double Time = 0.0;
	int32 Shot = -1;
	int32 Heard = 0;                         // of the shot's sounds
	sd::story::FilmTaskRun Task;             // the shot's (none: done)
	bool bTaskHeld = false;                  // its button was down in the last frame
	float Lived = 0.f;                       // seconds this shot has been on, however far the player has brought it
	float Blink = 0.f;                       // black for a moment: too late, once more
	double SaidFrom = -1.0;                  // when the line being said began, seconds into the film
	sd::story::Speech Speech;
	FVector Anchor = FVector::ZeroVector;    // the head the camera is set by, as the shot began
	bool bFollows = false;                   // the camera has found who it follows in this shot
	float Sharp = 0.f;                       // cm
	FSDFaceLight Lights[kMost][2];
	TArray<FBox2D> HeadsAt;                  // (testing: 0..1 across and down the picture between the bars)
	static inline int32 Frame = 0;           // (testing: pictures are named by the frame of all the films together)

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASDShowcaseFighter>> Cast;   // everybody of every shot, one after another ...
	TArray<int32> First;                           // ... and where each shot's begin
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Things;   // what is there in one shot only, by ...
	TArray<int32> ThingsShot;                          // ... which
	UPROPERTY(Transient)
	TArray<TObjectPtr<USpotLightComponent>> Lamps;     // the shot's own lamps, two each: for the floor, for the cast
	TArray<TWeakObjectPtr<ASDCutHead>> Heads;          // the shot's, one for each of its cast (none: nullptr)
	UPROPERTY(Transient)
	TObjectPtr<ASDBlood> Blood;                        // the film's own
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SoftEdge;     // over the picture while a shadow lies on the floor or gets up
	UPROPERTY(Transient)
	TObjectPtr<USDCutsceneWidget> Over;
};
