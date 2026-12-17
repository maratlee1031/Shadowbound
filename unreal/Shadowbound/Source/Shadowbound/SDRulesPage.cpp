#include "SDRulesPage.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "SDTitleGameMode.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	// a page per rule, each with its demonstration (ASDTitleGameMode::ShowDemo)
	struct FRulePage { const TCHAR* Title; const TCHAR* Text; const TCHAR* Demo; };
	const FRulePage kRules[] = {
		{TEXT("Win the Fight"),
		 TEXT("Take the other fighter's health down to nothing. Front punch, back punch, front kick and back kick each hit in their own way; press them one after another to string blows together."),
		 TEXT("attacks")},
		{TEXT("Block"),
		 TEXT("Hold Block to stop blows. A standing block stops high and mid attacks; crouch while you block to stop low and mid ones. Press Block just before a blow lands for a Perfect Block: you are not pushed back and can strike at once."),
		 TEXT("block")},
		{TEXT("Throw"),
		 TEXT("A throw goes straight through a block. Get close and press Throw to grab the other fighter; hold back as you press it to throw them the other way. If you are grabbed, press Throw at once to break free."),
		 TEXT("throw")},
		{TEXT("Special Moves and Meter"),
		 TEXT("A short motion of the stick and then a button makes a special move. Your meter fills as you hit, block and take blows; press Block during a special's wind-up to spend a bar on a stronger version."),
		 TEXT("specials")},
		{TEXT("Launchers"),
		 TEXT("Some strings end by throwing the other fighter into the air, and so do some stronger specials. Land up to two more attacks before they come down. A plain uppercut throws them up too, but it gives no time to follow."),
		 TEXT("attacks")},
		{TEXT("Fatal Blow"),
		 TEXT("When your health falls below 30%, press LT + RT (P on the keyboard) for the Fatal Blow. Blows cannot stop it while it starts, and each fighter has only one."),
		 TEXT("fatal_blow")},
		{TEXT("Execution"),
		 TEXT("A round ends when a fighter has no health left. They stay on their feet, dazed, and EXECUTION is called. Wait a moment, then press X (J on the keyboard) to execute them. Your second execution in a match is a different one."),
		 TEXT("executions")},
	};
	constexpr int32 kRuleCount = UE_ARRAY_COUNT(kRules);
}

void USDRulesPage::BuildLayout(UCanvasPanel* Root)
{
	// the left half shows the demonstration (on the stage, behind the menu); the right: the rule, over a shade
	constexpr double X = 1040.0;
	AddRightShade(Root, 760.0, 420.0, 0.6f);
	Number = AddText(Root, TEXT(""), MenuFont(18, true, 100), kGrey, kTopLeft, FVector2D(X, 250.0), kLeft);
	RuleTitle = AddText(Root, TEXT(""), MenuFont(56, true, 20), kWhite, kTopLeft, FVector2D(X, 304.0), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(X, 352.0), FVector2D(80.0, 3.0), kLeft);
	RuleText = AddText(Root, TEXT(""), MenuFont(21), FLinearColor(0.82f, 0.82f, 0.84f), kTopLeft, FVector2D(X, 382.0), FVector2D(0.0, 0.0));
	RuleText->SetAutoWrapText(true);
	RuleText->SetWrapTextAt(760.f);
	RuleText->SetLineHeightPercentage(1.25f);
	AddText(Root, TEXT("Left / Right   Page"), MenuFont(15), kGrey, kTopLeft, FVector2D(X, 760.0), kLeft);
	// one dot per page
	for (int32 i = 0; i < kRuleCount; ++i)
	{
		UBorder* Dot = AddBox(Root, kGrey, kTopLeft, FVector2D(X + 4.0 + i * 18.0, 720.0), FVector2D(8.0, 8.0));
		Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
		Dots.Add(Dot);
	}
}

void USDRulesPage::ShowRule(int32 InRule)
{
	Rule = FMath::Clamp(InRule, 0, kRuleCount - 1);
	SetText(Number, FString::Printf(TEXT("%d / %d"), Rule + 1, kRuleCount));
	SetText(RuleTitle, kRules[Rule].Title);
	SetText(RuleText, kRules[Rule].Text);
	for (int32 i = 0; i < Dots.Num(); ++i)
	{
		Dots[i]->SetBrushColor(i == Rule ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.3f));
	}
	if (ASDTitleGameMode* GM = Mode())
	{
		GM->ShowDemo(kRules[Rule].Demo);
	}
}

bool USDRulesPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	// left / right (or up / down): the pages; confirm: the next one; back: the menu
	switch (Input)
	{
	case ESDMenuInput::Back: if (TitleScreen) TitleScreen->ShowMenu(); return true;
	case ESDMenuInput::Up:
	case ESDMenuInput::Left: if (Rule > 0) ShowRule(Rule - 1); return true;
	case ESDMenuInput::Down:
	case ESDMenuInput::Right:
	case ESDMenuInput::Confirm:
		if (Rule < kRuleCount - 1) ShowRule(Rule + 1);
		else if (Input == ESDMenuInput::Confirm && TitleScreen) TitleScreen->ShowMenu();   // past the last page: done
		return true;
	default: return false;
	}
}
