#pragma once

#include "CoreMinimal.h"
#include "SDPhoto.h"
#include "SDTitlePage.h"
#include "SDPicturePage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

// Where the player's picture is chosen (the Profile page opens it): a photo of their own from this computer, or a fighter's
// face. A new photo is first laid in its square: moved with the stick or the arrows, made larger and smaller with the shoulder buttons.
UCLASS()
class USDPicturePage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Picture"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 From, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	// a tile: a new photo, the one there is, or a fighter
	struct FTile
	{
		enum class EKind : uint8 { New, Mine, Fighter } Kind = EKind::New;
		FString Fighter, Name;
		UTexture2D* Picture = nullptr;
	};
	void Lay();          // the tiles there are now
	void Refresh();
	void Choose();
	void AskForPhoto();
	void ShowCut();      // the part of the new photo inside the square
	void Leave();
	bool OnCutInput(ESDMenuInput Input);

	TArray<FTile> Tiles;
	int32 At = 0;
	FString Problem;             // the file was no picture
	bool bAsk = false;           // the window with the files opens next frame (this one's press is over by then)
	// a new photo being laid in its square
	bool bCutting = false;
	FSDPhoto Photo;
	FVector2D Middle = FVector2D::ZeroVector;   // of the square, in the photo's pixels
	double Zoom = 1.0;                          // 1: as much of it as fits

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Faces;
	TArray<FTile> Fighters;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PhotoTexture;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Edges;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Backs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Pictures;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Camera;
	UPROPERTY(Transient)
	TObjectPtr<UImage> Large;                   // the picture chosen, or the photo in its square
	UPROPERTY(Transient)
	TObjectPtr<UBorder> LargeEdge;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LargeIcon;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Words;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CutWords;
};
