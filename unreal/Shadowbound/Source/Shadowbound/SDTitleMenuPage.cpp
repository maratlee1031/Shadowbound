#include "SDTitleMenuPage.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "SDTitleGameMode.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kItemsTop = 232.0;
	constexpr double kItemStep = 45.0;
	constexpr double kIconsY = 880.0;
	constexpr double kIconStep = 130.0;
	constexpr double kIconBox = 70.0;    // the rounded square behind the chosen icon

	const TCHAR* kTabNames[] = {TEXT("Story"), TEXT("Versus"), TEXT("Learn")};
	constexpr int32 kTabCount = UE_ARRAY_COUNT(kTabNames);

	// the icons: a pictogram of Segoe Fluent Icons, its caption
	const TCHAR* kIconGlyphs[] = {TEXT("\xE702"), TEXT("\xE7FC"), TEXT("\xE713"), TEXT("\xE7E8")};
	const TCHAR* kIconNames[] = {TEXT("Controllers"), TEXT("Controls"), TEXT("Settings"), TEXT("Quit")};
	constexpr int32 kIconCount = UE_ARRAY_COUNT(kIconNames);
}

// each tab's entries: the name, what it does (an EAction)
static TArray<TArray<TTuple<const TCHAR*, int32>>> TabEntries()
{
	return {
		{{TEXT("Story"), 7}, {TEXT("Endless"), 8}},
		{{TEXT("Player vs Player"), 0}, {TEXT("Player vs CPU"), 1}, {TEXT("Online"), 9}},
		{{TEXT("How to Play"), 2}, {TEXT("Combo Trainer"), 3}},
	};
}

void USDTitleMenuPage::BuildLayout(UCanvasPanel* Root)
{
	AddTabRow(Root, TArray<const TCHAR*>(kTabNames, kTabCount), TabLabels, TabLines);
	int32 Longest = 0;
	for (const auto& Entries : TabEntries())
	{
		Longest = FMath::Max(Longest, Entries.Num());
	}
	for (int32 i = 0; i < Longest; ++i)
	{
		Items.Add(AddText(Root, TEXT(""), MenuFont(19, true), kWhite, kTopLeft, FVector2D(kMargin + kIndent, kItemsTop + i * kItemStep), kLeft));
	}
	BuildIcons(Root);
	ShowTab(0);
}

void USDTitleMenuPage::BuildIcons(UCanvasPanel* Root)
{
	for (int32 i = 0; i < kIconCount; ++i)
	{
		const FVector2D At(kMargin + 34.0 + i * kIconStep, kIconsY);
		// the chosen icon sits on a rounded red square
		UBorder* Back = AddBox(Root, FLinearColor::Transparent, kTopLeft, At, FVector2D(kIconBox, kIconBox));
		Back->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 8.f));
		IconBacks.Add(Back);
		IconGlyphs.Add(AddText(Root, kIconGlyphs[i], IconFont(32), kWhite, kTopLeft, At));
		IconLabels.Add(AddText(Root, kIconNames[i], MenuFont(14, true), kWhite, kTopLeft, At + FVector2D(0.0, kIconBox / 2 + 16.0)));
	}
}

void USDTitleMenuPage::ShowTab(int32 InTab)
{
	Tab = (InTab + kTabCount) % kTabCount;
	Item = 0;
	Refresh();
}

void USDTitleMenuPage::Refresh()
{
	const auto Entries = TabEntries();
	ShowChosenTab(TabLabels, TabLines, Tab);
	const auto& Mine = Entries[Tab];
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		SetText(Items[i], Mine.IsValidIndex(i) ? FString(Mine[i].Get<0>()) : FString());
		SetTextColor(Items[i], !bOnIcons && i == Item ? kRed : kWhite);
	}
	for (int32 i = 0; i < kIconCount; ++i)
	{
		const bool bChosen = bOnIcons && i == Icon;
		IconBacks[i]->SetBrushColor(bChosen ? kRed : FLinearColor::Transparent);
		SetTextColor(IconGlyphs[i], kWhite);
		SetTextColor(IconLabels[i], bChosen ? kRed : kWhite);
	}
}

bool USDTitleMenuPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	static constexpr EAction kIconActions[] = {EAction::Pads, EAction::Controls, EAction::Settings, EAction::Quit};
	const int32 Count = TabEntries()[Tab].Num();
	switch (Input)
	{
	case ESDMenuInput::PrevTab: bOnIcons = false; ShowTab(Tab - 1); return true;
	case ESDMenuInput::NextTab: bOnIcons = false; ShowTab(Tab + 1); return true;
	case ESDMenuInput::Left:
		if (bOnIcons) Icon = FMath::Max(Icon - 1, 0);
		else { ShowTab(Tab - 1); return true; }
		break;
	case ESDMenuInput::Right:
		if (bOnIcons) Icon = FMath::Min(Icon + 1, kIconCount - 1);
		else { ShowTab(Tab + 1); return true; }
		break;
	case ESDMenuInput::Up:
		if (bOnIcons) { bOnIcons = false; Item = Count - 1; }
		else Item = FMath::Max(Item - 1, 0);
		break;
	case ESDMenuInput::Down:
		// past the tab's last entry: down into the icons
		if (!bOnIcons && Item == Count - 1) bOnIcons = true;
		else if (!bOnIcons) ++Item;
		break;
	case ESDMenuInput::Confirm:
		Run(bOnIcons ? kIconActions[Icon] : EAction(TabEntries()[Tab][Item].Get<1>()));
		return true;
	default: return false;
	}
	Refresh();
	return true;
}

void USDTitleMenuPage::Run(EAction Action)
{
	ASDTitleGameMode* GM = Mode();
	switch (Action)
	{
	case EAction::Versus: if (TitleScreen) TitleScreen->OpenSides(); break;
	case EAction::Story: if (TitleScreen) TitleScreen->OpenStory(); break;
	case EAction::Endless: if (TitleScreen) TitleScreen->OpenEndless(); break;
	case EAction::Online: if (TitleScreen) TitleScreen->OpenOnline(); break;
	case EAction::VersusCpu: if (GM) GM->StartSelect(true); break;
	case EAction::HowToPlay: if (GM) GM->StartTutorial(); break;
	case EAction::ComboTrainer: if (GM) GM->StartSelect(true, true); break;   // the move lessons, with the fighter one picks
	case EAction::Controls: if (TitleScreen) TitleScreen->OpenControls(0); break;
	case EAction::Pads: if (TitleScreen) TitleScreen->OpenPads(); break;
	case EAction::Settings: if (TitleScreen) TitleScreen->OpenSettings(); break;
	case EAction::Quit: if (TitleScreen) TitleScreen->AskToQuit(); break;
	default: break;
	}
}
