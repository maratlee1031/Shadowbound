#pragma once

#include "CoreMinimal.h"
#include "SDTitlePage.h"
#include "SDRulesPage.generated.h"

class UBorder;
class UTextBlock;

// The title screen's How to Play: a page per rule. The left half shows the rule played out on the stage
// behind (ASDTitleGameMode::ShowDemo); the right half, the rule, over a shade. Left / right (or up / down)
// turn the pages, confirm goes to the next one (past the last: back to the menu), back to the menu.
UCLASS()
class USDRulesPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("How to Play"); }
	virtual bool UsesStage() const override { return true; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	// shows rule `Rule` (kept within the rules) and starts its demonstration
	void ShowRule(int32 Rule);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	int32 Rule = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Dots;   // one per page, the page shown red
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Number;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RuleTitle;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RuleText;
};
