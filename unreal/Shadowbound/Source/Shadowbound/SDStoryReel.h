#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SDScreenWidget.h"
#include "SDStoryReel.generated.h"

class ACameraActor;
class ASDCutscene;
class USDInkFilm;
class UBorder;
class UTextBlock;

// What may be asked when the films are over
enum class ESDStoryQuestion : uint8 { None, Help, Way };

// What stands between two fights of the story: films of data/cutscenes.json, one after another, in the fight's own place,
// and after them a question (the King offers his help; which way it is to end). It films with a camera of its own; whoever
// plays it lets the fight stand aside (ISDFightHost::StandAside) until it is done.
UCLASS()
class ASDStoryReel : public AActor
{
	GENERATED_BODY()

public:
	ASDStoryReel();
	// Films: their names, "+" between them (empty: only the question); Exposure: the f-number the place is exposed for.
	// bHold: only made ready, out of sight; Go() starts it without a moment's wait
	static ASDStoryReel* Play(UWorld* World, const FString& Films, ESDStoryQuestion Ask, float Exposure, float Lamps, bool bHold = false);
	bool IsReady() const;
	void Go();
	bool IsDone() const { return bDone; }
	// what was answered: 0 or 1, the first or the second choice (-1: nothing was asked)
	int32 Answer() const { return Answered; }
	// what the fight after all this is for: said last, a line on black (nothing to say: straight on)
	void SetReason(const FString& InReason) { Reason = InReason; }
	void Close();
	virtual void Tick(float DeltaSeconds) override;

private:
	void NextFilm();
	void AskNow();
	void SayReason();

	TArray<FString> Names;
	int32 At = -1;
	ESDStoryQuestion Question = ESDStoryQuestion::None;
	float FNumber = 2.8f;
	float LampStrength = 1.f;
	bool bGoing = false, bDone = false, bReasonSaid = false;
	int32 Answered = -1;
	FString Reason;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
	UPROPERTY(Transient)
	TObjectPtr<AActor> Before;   // the camera that filmed until now
	UPROPERTY(Transient)
	TObjectPtr<ASDCutscene> Film;
	UPROPERTY(Transient)
	TObjectPtr<USDInkFilm> Ink;   // ... or a scene of painted pictures (a name that begins with ink_)
	UPROPERTY(Transient)
	TObjectPtr<class USDStoryQuestionWidget> Asked;
};

// A question on black: who offers something and in which words, and the two answers side by side
// (with no answers given it is only a line to read: it goes by itself, or when pressed on)
UCLASS()
class USDStoryQuestionWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	void Ask(const FString& InWho, const FString& InWords, const TArray<FString>& InAnswers, const TArray<FString>& InNotes);
	int32 Answer() const { return Chosen; }
	bool IsOpen() const { return Time > 3.5f && Leaving < 0.f; }   // (testing: long enough up to be answered by itself)
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Refresh();

	FString Who, Words;
	TArray<FString> Answers, Notes;
	int32 Choice = 0, Chosen = -1;
	float Time = 0.f, Leaving = -1.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Lines;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Under;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Marks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Rest;
};
