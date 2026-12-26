#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDProfilePage.generated.h"

class UBorder;
class UTextBlock;
class USDProfileSheet;

// The title screen's Profile page: the player this computer has, and all they have done in the game's fights (USDProfileSheet
// paints it). From here the way goes to their friends, their trophies and
// the leaderboard, and the name and the picture are changed.
UCLASS()
class USDProfilePage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Profile"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 From, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	int32 Row = 0;

	UPROPERTY(Transient)
	TObjectPtr<USDProfileSheet> Sheet;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Buttons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Labels;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Icons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Values;   // (how many friends, trophies ...)
};
