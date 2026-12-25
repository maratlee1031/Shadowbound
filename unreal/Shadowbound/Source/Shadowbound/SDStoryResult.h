#pragma once

#include "CoreMinimal.h"
#include "SDFightMenu.h"
#include "SDScreenWidget.h"
#include "SDStoryResult.generated.h"

class UBorder;
class UTextBlock;

// After a story fight, over its last picture: the goals met, then the next fight, the same again or
// back to the story; after the King's last fight what becomes of the throne, and that ending.
// What came of the fight is USDStoryMode's.
UCLASS()
class ASDStoryResult : public ASDFightMenu
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	void Show();
	// one of the widget's choices
	void Choose(const FString& What);

private:
	bool bLeft = false;
};

UCLASS()
class USDStoryResultWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	void Init(ASDStoryResult* InMenu) { Menu = InMenu; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void BuildStory(UCanvasPanel* Root);
	void AddChoice(UCanvasPanel* Root, const FString& What, const FString& Words, const FString& Note = FString());
	void Refresh();

	TWeakObjectPtr<ASDStoryResult> Menu;
	double NextY = 0.0;     // the next choice's place
	int32 Choice = 0;
	float Time = 0.f;
	TArray<FString> Whats;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Choices;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Bars;
};
