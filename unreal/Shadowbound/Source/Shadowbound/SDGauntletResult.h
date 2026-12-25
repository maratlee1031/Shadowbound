#pragma once

#include "CoreMinimal.h"
#include "SDFightMenu.h"
#include "SDScreenWidget.h"
#include "SDGauntletResult.generated.h"

class UBorder;
class UTextBlock;

// After a fight of the gauntlet, over its last picture: what the win gives (the beaten rival's power, or a rest) and who
// comes next; or how far the run got. What there is to take is USDGauntlet's.
UCLASS()
class ASDGauntletResult : public ASDFightMenu
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	void Show();
	// the widget's choice: a prize (0 ..), or one of these
	void Choose(int32 What);
	static constexpr int32 kNewRun = -1, kLeave = -2;

private:
	void PressForTest();   // -sdresultpress: a picture of each result (r00.png ...), and its first choice taken, to the run's end

	bool bLeft = false;
	int32 TestFrames = 0;
};

UCLASS()
class USDGauntletResultWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	void Init(ASDGauntletResult* InMenu) { Menu = InMenu; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void AddChoice(UCanvasPanel* Root, int32 What, const FString& Words, const FString& Note = FString());
	void Refresh();

	TWeakObjectPtr<ASDGauntletResult> Menu;
	double NextY = 0.0;   // the next choice's place
	double Column = 0.0;    // the left edge of the words
	int32 Choice = 0;
	float Time = 0.f;
	TArray<int32> Whats;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Choices;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Bars;
};
