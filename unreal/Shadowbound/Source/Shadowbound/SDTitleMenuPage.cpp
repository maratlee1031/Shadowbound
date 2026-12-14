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
	constexpr float kCardSeconds = 6.f;
	constexpr double kCardWidth = USDTitleWidget::CardPictureWidth;
	constexpr double kCardHeight = USDTitleWidget::CardPictureHeight;

	const TCHAR* kTabNames[] = {TEXT("Versus"), TEXT("Practice"), TEXT("Learn")};
	constexpr int32 kTabCount = UE_ARRAY_COUNT(kTabNames);

	// the icons: a pictogram of Segoe Fluent Icons, its caption
	const TCHAR* kIconGlyphs[] = {TEXT("\xE7FC"), TEXT("\xE7E8")};
	const TCHAR* kIconNames[] = {TEXT("Controls"), TEXT("Quit")};
	constexpr int32 kIconCount = UE_ARRAY_COUNT(kIconNames);
}

// each tab's entries: the name, what it does (an EAction)
static TArray<TArray<TTuple<const TCHAR*, int32>>> TabEntries()
{
	return {
		{{TEXT("Player vs Player"), 0}, {TEXT("Player vs CPU"), 1}},
		{{TEXT("Training"), 2}},
		{{TEXT("How to Play"), 3}, {TEXT("Controls"), 5}},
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
	BuildCard(Root);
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

void USDTitleMenuPage::BuildCard(UCanvasPanel* Root)
{
	// a wide picture, a dark strip under it with the name and a sentence, a dot per card under that
	const FVector2D Anchor(1.0, 1.0);
	const FVector2D Size(kCardWidth, kCardHeight);
	const FVector2D At(-86.0, -250.0);   // the picture's bottom right corner
	CardFrame = AddBox(Root, FLinearColor::Transparent, Anchor, At + FVector2D(3.0, 61.0), Size + FVector2D(6.0, 64.0), FVector2D(1.0, 1.0));
	CardParts.Add(CardFrame);
	CardPicture = AddImage(Root, nullptr, Anchor, At, Size, FVector2D(1.0, 1.0));
	CardParts.Add(CardPicture);
	CardParts.Add(AddBox(Root, FLinearColor(0.1f, 0.1f, 0.11f, 0.92f), Anchor, At, FVector2D(Size.X, 58.0), FVector2D(1.0, 0.0)));
	CardName = AddText(Root, TEXT(""), MenuFont(15, true, 40), kWhite, Anchor, At + FVector2D(-Size.X + 12.0, 17.0), kLeft);
	CardIntro = AddText(Root, TEXT(""), MenuFont(13), kGrey, Anchor, At + FVector2D(-Size.X + 12.0, 40.0), kLeft);
	CardParts.Add(CardName);
	CardParts.Add(CardIntro);
	for (UWidget* W : CardParts)
	{
		W->SetVisibility(ESlateVisibility::Hidden);
	}
}

void USDTitleMenuPage::AddCard(const FSDCharacterCard& Card)
{
	Cards.Add(Card);
	// one dot per card under it
	if (RootPanel)
	{
		const double Centre = -86.0 - kCardWidth / 2;
		UBorder* Dot = AddBox(RootPanel, kGrey, FVector2D(1.0, 1.0), FVector2D(Centre, -168.0), FVector2D(7.0, 7.0));
		Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.5f));
		CardDots.Add(Dot);
		for (int32 i = 0; i < CardDots.Num(); ++i)
		{
			// centred under the strip
			if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(CardDots[i]->Slot))
			{
				S->SetPosition(FVector2D(Centre - (CardDots.Num() - 1) * 8.0 + i * 16.0, -168.0));
			}
		}
	}
	// the card shows once there is one
	for (UWidget* W : CardParts)
	{
		W->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	ShowCard(CardShown < 0 ? 0 : CardShown);
}

void USDTitleMenuPage::ShowCard(int32 Card)
{
	if (!Cards.IsValidIndex(Card))
	{
		return;
	}
	CardShown = Card;
	CardTime = 0.f;
	if (Cards[Card].Portrait)
	{
		CardPicture->SetBrushResourceObject(Cards[Card].Portrait);
	}
	SetText(CardName, Cards[Card].Name);
	SetText(CardIntro, Cards[Card].Intro);
	for (int32 i = 0; i < CardDots.Num(); ++i)
	{
		CardDots[i]->SetBrushColor(i == Card ? kWhite : FLinearColor(1.f, 1.f, 1.f, 0.3f));
	}
}

void USDTitleMenuPage::Update(float DeltaTime, bool bOpen)
{
	// the cards take turns, except while the cursor is on the card or another page is open
	CardTime += DeltaTime;
	if (Cards.Num() > 1 && CardTime > kCardSeconds && !bOnCard && bOpen)
	{
		ShowCard((CardShown + 1) % Cards.Num());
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
	if (CardFrame)
	{
		CardFrame->SetBrushColor(bOnCard ? kRed : FLinearColor::Transparent);
	}
	for (int32 i = 0; i < kIconCount; ++i)
	{
		const bool bChosen = bOnIcons && !bOnCard && i == Icon;
		IconBacks[i]->SetBrushColor(bChosen ? kRed : FLinearColor::Transparent);
		SetTextColor(IconGlyphs[i], kWhite);
		SetTextColor(IconLabels[i], bChosen ? kRed : kWhite);
	}
}

bool USDTitleMenuPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (bOnCard)
	{
		// on the card: left to the icons, up to the list, right to the next character, confirm opens its page
		switch (Input)
		{
		case ESDMenuInput::Left: bOnCard = false; bOnIcons = true; Icon = kIconCount - 1; break;
		case ESDMenuInput::Up: bOnCard = false; bOnIcons = false; break;
		case ESDMenuInput::Right: if (Cards.Num() > 0) ShowCard((CardShown + 1) % Cards.Num()); break;
		case ESDMenuInput::Confirm: if (TitleScreen) TitleScreen->ShowStory(CardShown); return true;
		case ESDMenuInput::PrevTab: bOnCard = false; bOnIcons = false; ShowTab(Tab - 1); return true;
		case ESDMenuInput::NextTab: bOnCard = false; bOnIcons = false; ShowTab(Tab + 1); return true;
		default: return false;
		}
		Refresh();
		return true;
	}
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
		// right of the last icon: the character card
		if (bOnIcons && Icon == kIconCount - 1 && Cards.Num() > 0) bOnCard = true;
		else if (bOnIcons) Icon = Icon + 1;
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
		Run(bOnIcons ? (Icon == 0 ? EAction::Controls : EAction::Quit) : EAction(TabEntries()[Tab][Item].Get<1>()));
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
	case EAction::Versus: if (GM) GM->StartSelect(false); break;
	case EAction::VersusCpu: if (GM) GM->StartSelect(true); break;
	case EAction::Training: if (GM) GM->StartSelect(true, true); break;
	case EAction::HowToPlay: if (TitleScreen) TitleScreen->OpenRules(0); break;
	case EAction::Controls: if (TitleScreen) TitleScreen->OpenControls(0); break;
	case EAction::Quit: if (GM) GM->QuitGame(); break;
	default: break;
	}
}
