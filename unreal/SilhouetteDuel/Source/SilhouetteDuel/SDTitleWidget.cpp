#include "SDTitleWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "SDTitleGameMode.h"

namespace
{
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kFaint(1.f, 1.f, 1.f, 0.25f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	const FLinearColor kBlue(0.45f, 0.75f, 1.f);   // the line about what is chosen
	const FVector2D kTopLeft(0.0, 0.0);
	const FVector2D kLeft(0.0, 0.5);    // text aligned by its left edge
	constexpr double kMargin = 90.0;
	constexpr double kIndent = 56.0;     // the tabs and the list start a little right of the heading
	constexpr double kItemsTop = 232.0;
	constexpr double kItemStep = 45.0;
	constexpr double kIconsY = 846.0;
	constexpr double kIconStep = 130.0;
	constexpr double kIconBox = 70.0;    // the rounded square behind the chosen icon
	constexpr float kFadeIn = 1.2f;
	constexpr float kCardSeconds = 6.f;
	constexpr double kCardWidth = USDTitleWidget::CardPictureWidth;
	constexpr double kCardHeight = USDTitleWidget::CardPictureHeight;

	const TCHAR* kTabNames[] = {TEXT("Versus"), TEXT("Practice"), TEXT("Learn")};
	constexpr int32 kTabCount = UE_ARRAY_COUNT(kTabNames);

	// the icons: a pictogram of Segoe Fluent Icons, its caption
	const TCHAR* kIconGlyphs[] = {TEXT("\xE7FC"), TEXT("\xE7E8")};
	const TCHAR* kIconNames[] = {TEXT("Controls"), TEXT("Quit")};
	constexpr int32 kIconCount = UE_ARRAY_COUNT(kIconNames);

	// the controls page: what, on the keyboard, on a pad
	const TCHAR* kControls[][3] = {
		{TEXT("Walk"), TEXT("A / D"), TEXT("Left stick")},
		{TEXT("Jump / Crouch"), TEXT("W / S"), TEXT("Up / Down")},
		{TEXT("Front punch"), TEXT("U"), TEXT("X")},
		{TEXT("Back punch"), TEXT("I"), TEXT("Y")},
		{TEXT("Front kick"), TEXT("J"), TEXT("A")},
		{TEXT("Back kick"), TEXT("K"), TEXT("B")},
		{TEXT("Block"), TEXT("L"), TEXT("RT")},
		{TEXT("Throw"), TEXT("O"), TEXT("LB")},
		{TEXT("Fatal Blow"), TEXT("P"), TEXT("LT + RT")},
	};
}

// each tab's entries
static TArray<TArray<TTuple<const TCHAR*, const TCHAR*, int32>>> TabEntries()
{
	return {
		{{TEXT("Player vs Player"), TEXT("Two players on one screen."), 0},
		 {TEXT("Player vs CPU"), TEXT("Fight the computer."), 1}},
		{{TEXT("Training"), TEXT("Try your moves on a dummy that never goes down. Keys 7 / 8 / 9: it stands, blocks, crouches."), 2}},
		{{TEXT("How to Play"), TEXT("The buttons and what they do."), 3}},
	};
}

void USDTitleWidget::BuildLayout(UCanvasPanel* Root)
{
	Canvas = Root;
	Heading = AddText(Root, TEXT("SilhouetteDuel"), MenuFont(34, true), kWhite, kTopLeft, FVector2D(kMargin, 78.0), kLeft);
	BuildTabs(Root);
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
	BuildPlayerBox(Root);
	BuildCard(Root);
	BuildHelp(Root);

	// what the chosen item does, in blue over a faint line; then the buttons
	About = AddText(Root, TEXT(""), MenuFont(18), kBlue, FVector2D(0.0, 1.0), FVector2D(kMargin, -112.0), kLeft);
	AddBox(Root, kFaint, FVector2D(0.0, 1.0), FVector2D(kMargin, -92.0), FVector2D(820.0, 1.0), FVector2D(0.0, 0.5));
	BuildHints(Root);

	ShowTab(0);
	ShowHelp(false);
	Root->SetRenderOpacity(0.f);
}

void USDTitleWidget::BuildTabs(UCanvasPanel* Root)
{
	// LB | Versus | Practice | Learn | RB in a row that sizes itself; a red line under the chosen tab
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TabRow = Row;
	UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row);
	RowSlot->SetAnchors(FAnchors(0.f, 0.f));
	RowSlot->SetPosition(FVector2D(kMargin + kIndent, 142.0));
	RowSlot->SetAlignment(kLeft);
	RowSlot->SetAutoSize(true);

	auto Key = [this, Row](const TCHAR* Name)
	{
		UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Box->SetBrushColor(FLinearColor(0.7f, 0.7f, 0.72f));
		Box->SetPadding(FMargin(7.f, 1.f));
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Name));
		T->SetFont(MenuFont(12, true));
		T->SetColorAndOpacity(FSlateColor(FLinearColor(0.05f, 0.05f, 0.06f)));
		Box->SetContent(T);
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Box);
		S->SetVerticalAlignment(VAlign_Center);
	};
	auto Divider = [this, Row]()
	{
		UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Line->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.35f));
		Line->SetPadding(FMargin(1.f, 11.f));
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Line);
		S->SetVerticalAlignment(VAlign_Center);
	};

	Key(TEXT("LB"));
	for (int32 t = 0; t < kTabCount; ++t)
	{
		if (t > 0)
		{
			Divider();
		}
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(FText::FromString(kTabNames[t]));
		Label->SetFont(MenuFont(17, true));
		UVerticalBoxSlot* LabelSlot = Column->AddChildToVerticalBox(Label);
		LabelSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 6.f));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Line->SetBrushColor(kRed);
		Line->SetPadding(FMargin(0.f, 2.f));
		UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(Line);
		LineSlot->SetHorizontalAlignment(HAlign_Fill);
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Column);
		S->SetPadding(FMargin(34.f, 0.f));
		S->SetVerticalAlignment(VAlign_Center);
		TabLabels.Add(Label);
		TabLines.Add(Line);
	}
	Key(TEXT("RB"));
}

void USDTitleWidget::BuildIcons(UCanvasPanel* Root)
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

void USDTitleWidget::BuildPlayerBox(UCanvasPanel* Root)
{
	// a dark bar with the player's name; a white disc with a person on it over its right end
	const FVector2D Anchor(1.0, 0.0);
	const FVector2D At(-96.0, 84.0);   // the disc's centre
	constexpr double Disc = 76.0;
	AddBox(Root, FLinearColor(0.13f, 0.13f, 0.14f, 0.9f), Anchor, At, FVector2D(300.0, 52.0), FVector2D(1.0, 0.5));
	AddText(Root, TEXT("PLAYER 1"), MenuFont(15, true, 40), kWhite, Anchor, At + FVector2D(-280.0, 0.0), kLeft);
	UBorder* Round = AddBox(Root, FLinearColor::White, Anchor, At, FVector2D(Disc, Disc));
	Round->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Disc / 2));
	AddText(Root, TEXT("\xE77B"), IconFont(30), FLinearColor(0.08f, 0.08f, 0.09f), Anchor, At, FVector2D(0.5, 0.5));   // a person
}

void USDTitleWidget::BuildHints(UCanvasPanel* Root)
{
	// the buttons, as round pad buttons (A, B) and key caps (LB / RB), each with what it does
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row);
	RowSlot->SetAnchors(FAnchors(0.f, 1.f));
	RowSlot->SetPosition(FVector2D(kMargin, -52.0));
	RowSlot->SetAlignment(kLeft);
	RowSlot->SetAutoSize(true);
	auto Button = [this, Row](const TCHAR* Name, bool bRound)
	{
		UBorder* Cap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		if (bRound)
		{
			Cap->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent, 13.f, FLinearColor(0.85f, 0.85f, 0.87f), 1.5f));
			Cap->SetPadding(FMargin(0.f));
		}
		else
		{
			Cap->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.7f, 0.7f, 0.72f), 3.f));
			Cap->SetPadding(FMargin(6.f, 1.f));
		}
		Cap->SetHorizontalAlignment(HAlign_Center);
		Cap->SetVerticalAlignment(VAlign_Center);
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Name));
		T->SetFont(MenuFont(bRound ? 13 : 11, true));
		T->SetColorAndOpacity(FSlateColor(bRound ? FLinearColor(0.85f, 0.85f, 0.87f) : FLinearColor(0.05f, 0.05f, 0.06f)));
		Cap->SetContent(T);
		UWidget* Shown = Cap;
		if (bRound)
		{
			// a circle: the cap kept square
			USizeBox* Square = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Square->SetWidthOverride(26.f);
			Square->SetHeightOverride(26.f);
			Square->SetContent(Cap);
			Shown = Square;
		}
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Shown);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(bRound ? 0.f : 2.f, 0.f));
	};
	auto Label = [this, Row](const TCHAR* Text)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Text));
		T->SetFont(MenuFont(15));
		T->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.87f)));
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(T);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(8.f, 0.f, 30.f, 0.f));
	};
	Button(TEXT("A"), true);
	Label(TEXT("Confirm"));
	Button(TEXT("B"), true);
	Label(TEXT("Back"));
	Button(TEXT("LB"), false);
	Button(TEXT("RB"), false);
	Label(TEXT("Tabs"));
}

void USDTitleWidget::BuildCard(UCanvasPanel* Root)
{
	// a wide picture, a dark strip under it with the name and a sentence, a dot per card under that
	const FVector2D Anchor(1.0, 1.0);
	const FVector2D Size(kCardWidth, kCardHeight);
	const FVector2D At(-86.0, -250.0);   // the picture's bottom right corner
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

void USDTitleWidget::BuildHelp(UCanvasPanel* Root)
{
	const double Columns[3] = {kMargin + 40.0, kMargin + 360.0, kMargin + 520.0};
	Help.Add(AddText(Root, TEXT("Keyboard"), MenuFont(16, true), kGrey, kTopLeft, FVector2D(Columns[1], kItemsTop - 10.0), kLeft));
	Help.Add(AddText(Root, TEXT("Pad"), MenuFont(16, true), kGrey, kTopLeft, FVector2D(Columns[2], kItemsTop - 10.0), kLeft));
	for (int32 r = 0; r < int32(UE_ARRAY_COUNT(kControls)); ++r)
	{
		for (int32 c = 0; c < 3; ++c)
		{
			Help.Add(AddText(Root, kControls[r][c], MenuFont(19, c == 0), kWhite, kTopLeft, FVector2D(Columns[c], kItemsTop + 34.0 + r * 42.0), kLeft));
		}
	}
}

void USDTitleWidget::AddCharacterCard(const FString& Name, const FString& Intro, UTexture* Portrait)
{
	Cards.Add({Name, Intro, Portrait});
	// one dot per card under it
	if (Canvas)
	{
		const double Centre = -86.0 - kCardWidth / 2;
		UBorder* Dot = AddBox(Canvas, kGrey, FVector2D(1.0, 1.0), FVector2D(Centre, -168.0), FVector2D(7.0, 7.0));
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
	if (CardShown < 0)
	{
		for (UWidget* W : CardParts)
		{
			W->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		ShowCard(0);
	}
	else
	{
		ShowCard(CardShown);
	}
}

void USDTitleWidget::ShowCard(int32 Card)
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

void USDTitleWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (RootPanel)
	{
		RootPanel->SetRenderOpacity(FMath::Clamp(Time / kFadeIn, 0.f, 1.f));
	}
	CardTime += DeltaTime;
	if (Cards.Num() > 1 && CardTime > kCardSeconds)
	{
		ShowCard((CardShown + 1) % Cards.Num());
	}
}

void USDTitleWidget::ShowTab(int32 InTab)
{
	Tab = (InTab + kTabCount) % kTabCount;
	Item = 0;
	Refresh();
}

void USDTitleWidget::ShowHelp(bool bShow)
{
	bHelp = bShow;
	SetText(Heading, bShow ? TEXT("How to Play") : TEXT("SilhouetteDuel"));
	const ESlateVisibility Menu = bShow ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible;
	TabRow->SetVisibility(Menu);
	for (UTextBlock* T : Items) T->SetVisibility(Menu);
	for (UTextBlock* T : IconGlyphs) T->SetVisibility(Menu);
	for (UTextBlock* T : IconLabels) T->SetVisibility(Menu);
	for (UBorder* B : IconBacks) B->SetVisibility(Menu);
	for (UWidget* W : Help)
	{
		W->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	Refresh();
}

void USDTitleWidget::Refresh()
{
	const auto Entries = TabEntries();
	for (int32 t = 0; t < kTabCount; ++t)
	{
		TabLabels[t]->SetColorAndOpacity(FSlateColor(t == Tab ? kWhite : kGrey));
		TabLines[t]->SetBrushColor(t == Tab ? kRed : FLinearColor::Transparent);
	}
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
	FString Line;
	if (bHelp) Line = TEXT("Back: the main menu.");
	else if (bOnIcons) Line = Icon == 0 ? TEXT("The buttons and what they do.") : TEXT("Close the game.");
	else if (Mine.IsValidIndex(Item)) Line = Mine[Item].Get<1>();
	SetText(About, Line);
}

bool USDTitleWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Time < 0.4f)
	{
		return false;
	}
	if (bHelp)
	{
		if (Input == ESDMenuInput::Back || Input == ESDMenuInput::Confirm)
		{
			ShowHelp(false);
			return true;
		}
		return false;
	}
	const int32 Count = TabEntries()[Tab].Num();
	switch (Input)
	{
	case ESDMenuInput::PrevTab: bOnIcons = false; ShowTab(Tab - 1); return true;
	case ESDMenuInput::NextTab: bOnIcons = false; ShowTab(Tab + 1); return true;
	case ESDMenuInput::Left:
		if (bOnIcons) Icon = (Icon + kIconCount - 1) % kIconCount;
		else { ShowTab(Tab - 1); return true; }
		break;
	case ESDMenuInput::Right:
		if (bOnIcons) Icon = (Icon + 1) % kIconCount;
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
		Run(bOnIcons ? (Icon == 0 ? EAction::HowToPlay : EAction::Quit) : EAction(TabEntries()[Tab][Item].Get<2>()));
		return true;
	default: return false;
	}
	Refresh();
	return true;
}

void USDTitleWidget::Run(EAction Action)
{
	ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr;
	switch (Action)
	{
	case EAction::Versus: if (GM) GM->StartSelect(false); break;
	case EAction::VersusCpu: if (GM) GM->StartSelect(true); break;
	case EAction::Training: if (GM) GM->StartSelect(true, true); break;
	case EAction::HowToPlay: ShowHelp(true); break;
	case EAction::Quit: if (GM) GM->QuitGame(); break;
	default: break;
	}
}
