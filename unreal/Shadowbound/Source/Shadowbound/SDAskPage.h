#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDAskPage.generated.h"

class UTextBlock;

// A question on the title screen with two answers (leave the game? learn the basics first?). Going back is the second
UCLASS()
class USDAskPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	// before it is opened. First, Second: the answers, and what each does; First is the one the cursor starts on
	void Ask(const FString& Question, const FString& Line, const FString& First, TFunction<void()> OnFirst, const FString& Second, TFunction<void()> OnSecond);
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	int32 Choice = 0;
	TFunction<void()> Answers[2];
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QuestionText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LineText;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> AnswerTexts;
};
