#pragma once

#include "CoreMinimal.h"
#include "SDGameInstance.h"
#include "SDScreenWidget.h"
#include "SDResultWidget.generated.h"

class UBorder;
class UTextBlock;

// What the match's result shows, on the right of the picture (the fight's last one stays up behind it): whose side won
// and the winner's name, how the match ended, a small table (rounds, best combo for each side, the match's
// length), and the three choices. It only shows; ASDResultMenu does what is chosen.
UCLASS()
class USDResultWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// before it is shown: the menu that does what is chosen, the match and its two characters' names (left side first)
	void Init(class ASDResultMenu* InMenu, const FSDMatchResult& InResult, const FString& LeftName, const FString& RightName, bool bVersusCpu, const FString& InCalled);
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Refresh();

	TWeakObjectPtr<ASDResultMenu> Menu;
	FSDMatchResult Result;
	FString Names[2];
	bool bCpu = true;
	FString Called;   // what the winner calls itself ("": nothing)
	int32 Choice = 0;
	float Time = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Choices;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ChoiceBars;   // a short red bar left of the chosen one
};
