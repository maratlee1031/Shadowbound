#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDStoryPage.generated.h"

class UTextBlock;

// The title screen's page about one character. The left half shows the character moving on the stage
// behind (ASDTitleGameMode::ShowStory); the right half, its name, how it fights and its story, over a
// shade. Up / down (or left / right) go to the other characters, back to the menu.
UCLASS()
class USDStoryPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Characters"); }
	virtual bool UsesStage() const override { return true; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	// the character the page is about
	void ShowCharacter(const FSDCharacterCard& Card);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StyleText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StoryText;
};
