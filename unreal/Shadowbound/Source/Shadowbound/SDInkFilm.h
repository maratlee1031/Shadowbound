#pragma once

#include "CoreMinimal.h"
#include "SDScreenWidget.h"
#include "SDInkFilm.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class USDLivingPicture;
class UTexture2D;

// One thing said in a painted scene, and the picture it is said over
struct FSDInkBeat
{
	FString Picture;          // data/ui/story/<picture>.jpg (empty: words alone, on black)
	FString Who, Words;
	FString Voice;            // a sound's package (empty: nobody speaks)
	float Seconds = 2.f;      // how long it is said
	FVector2D Eye = FVector2D(0.5, 0.45);   // what the picture draws near to
};

// A scene of the story in painted pictures: one after another, slowly drawing near, with who speaks and the words on a
// stroke of ink below. A line goes on by itself when it has been said; confirm: on at once, back: past the scene.
// The scenes are written in data/redmoon.json ("scenes").
UCLASS()
class USDInkFilm : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// (nullptr: there is no such scene)
	static USDInkFilm* Play(UWorld* World, const FString& Name);
	// every sound the scenes need, for the package (SDCookList)
	static TArray<FString> Voices();
	void Advance(float DeltaSeconds);
	bool IsDone() const { return bDone; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Go(int32 To);
	void Show();
	void TakePicture();

	TArray<FSDInkBeat> Beats;
	FString Music;
	int32 Beat = -1;
	int32 Front = 0;          // which of the two images has the picture of now
	float Time = 0.f;         // seconds of this line
	float Seen[2] = {0.f, 0.f};   // ... and of each image's picture
	float Leaving = -1.f;
	bool bDone = false;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> Pictures;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USDLivingPicture>> Layers;
	FString Painted[2];
	FVector2D Eyes[2];
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Black;
	UPROPERTY(Transient)
	TObjectPtr<UImage> Stroke;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Words;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Middle;   // the words of a line on black
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Hint;
};
