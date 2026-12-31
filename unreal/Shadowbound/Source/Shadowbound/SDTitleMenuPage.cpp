#include "SDTitleMenuPage.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "SDControlsPage.h"
#include "SDTitleGameMode.h"
#include "SDTitleWidget.h"
#include "Blueprint/WidgetTree.h"
#include "SDLeaderboard.h"
#include "SDTrophyPage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kItemsTop = 232.0;
	constexpr double kItemStep = 45.0;
	constexpr double kIconsY = 880.0;
	constexpr double kIconStep = 130.0;
	constexpr double kIconBox = 70.0;    // the rounded square behind the chosen icon

	constexpr double kCornerRight = 58.0, kCornerUp = 96.0;   // the card at the bottom right

	const TCHAR* kTabNames[] = {TEXT("Story"), TEXT("Duels"), TEXT("Versus"), TEXT("Learn")};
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
		{{TEXT("Red Moon"), 11}},
		{{TEXT("New Run"), 7}},
		{{TEXT("Player vs Player"), 0}, {TEXT("Player vs CPU"), 1}, {TEXT("Online"), 8}},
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
	Corner = WidgetTree->ConstructWidget<USDNextTrophyCard>(USDNextTrophyCard::StaticClass());
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Corner);
	Slot->SetAnchors(FAnchors(1.f, 1.f));
	Slot->SetAlignment(FVector2D(1.0, 1.0));
	Slot->SetPosition(FVector2D(-kCornerRight, -kCornerUp));
	Slot->SetSize(FVector2D(USDNextTrophyCard::kWidth, USDNextTrophyCard::kHeight));
	ShowTab(0);
}

void USDTitleMenuPage::OnOpened()
{
	Refresh();   // (back from a page: the cursor is where it was)
	if (USDLeaderboard* Board = USDLeaderboard::Get(this))
	{
		Board->Ask();
	}
}

void USDTitleMenuPage::Update(float DeltaTime, bool bOpen)
{
	if (bOpen)
	{
		Corner->Advance(DeltaTime);
	}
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
		SetTextColor(Items[i], !bOnIcons && !bOnCard && i == Item ? kRed : kWhite);
	}
	for (int32 i = 0; i < kIconCount; ++i)
	{
		const bool bChosen = bOnIcons && i == Icon;
		IconBacks[i]->SetBrushColor(bChosen ? kRed : FLinearColor::Transparent);
		SetTextColor(IconGlyphs[i], kWhite);
		SetTextColor(IconLabels[i], bChosen ? kRed : kWhite);
	}
	if (TitleScreen) TitleScreen->ChooseCard(bOnCard);
}

bool USDTitleMenuPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	static constexpr EAction kIconActions[] = {EAction::Pads, EAction::Controls, EAction::Settings, EAction::Quit};
	const int32 Count = TabEntries()[Tab].Num();
	switch (Input)
	{
	case ESDMenuInput::PrevTab: bOnIcons = bOnCard = false; ShowTab(Tab - 1); return true;
	case ESDMenuInput::NextTab: bOnIcons = bOnCard = false; ShowTab(Tab + 1); return true;
	case ESDMenuInput::Left:
		if (bOnCard) { bOnCard = false; break; }   // (back to the list)
		if (bOnIcons) Icon = FMath::Max(Icon - 1, 0);
		else { ShowTab(Tab - 1); return true; }
		break;
	case ESDMenuInput::Right:
		if (bOnCard) return false;
		if (bOnIcons) Icon = FMath::Min(Icon + 1, kIconCount - 1);
		else { ShowTab(Tab + 1); return true; }
		break;
	case ESDMenuInput::Up:
		if (bOnCard) return false;
		if (bOnIcons) { bOnIcons = false; Item = Count - 1; }
		else if (Item > 0) --Item;
		else bOnCard = true;   // past the tab's first entry: up to the player's card
		break;
	case ESDMenuInput::Down:
		// past the tab's last entry: down into the icons
		if (bOnCard) bOnCard = false;
		else if (!bOnIcons && Item == Count - 1) bOnIcons = true;
		else if (!bOnIcons) ++Item;
		break;
	case ESDMenuInput::Confirm:
		Run(bOnCard ? EAction::Profile : bOnIcons ? kIconActions[Icon] : EAction(TabEntries()[Tab][Item].Get<1>()));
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
	case EAction::Gauntlet: if (TitleScreen) TitleScreen->OpenGauntlet(); break;
	case EAction::Online: if (TitleScreen) TitleScreen->OpenOnline(); break;
	case EAction::VersusCpu: if (GM) GM->StartSelect(true); break;
	case EAction::HowToPlay: if (GM) GM->StartTutorial(); break;
	case EAction::ComboTrainer: if (GM) GM->StartSelect(true, true); break;   // the move lessons, with the fighter one picks
	case EAction::Controls: if (TitleScreen) TitleScreen->OpenControls(USDControlsPage::Held()); break;
	case EAction::Profile: if (TitleScreen) TitleScreen->OpenProfile(); break;
	case EAction::Pads: if (TitleScreen) TitleScreen->OpenPads(); break;
	case EAction::Settings: if (TitleScreen) TitleScreen->OpenSettings(); break;
	case EAction::Quit: if (TitleScreen) TitleScreen->AskToQuit(); break;
	default: break;
	}
}
