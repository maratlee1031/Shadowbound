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
	BuildStory(Root);   // first: its picture lies under the heading and the hints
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
	BuildClock(Root);
	BuildCard(Root);
	BuildHelp(Root);

	// what the chosen item does, in blue over a faint line; then the buttons
	About = AddText(Root, TEXT(""), MenuFont(18), kBlue, FVector2D(0.0, 1.0), FVector2D(kMargin, -112.0), kLeft);
	AddBox(Root, kFaint, FVector2D(0.0, 1.0), FVector2D(kMargin, -92.0), FVector2D(820.0, 1.0), FVector2D(0.0, 0.5));
	BuildHints(Root);

	ShowTab(0);
	ShowPage(EPage::Menu);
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

void USDTitleWidget::BuildClock(UCanvasPanel* Root)
{
	// a dark bar with the date and time; a white disc with a clock on it over its right end
	const FVector2D Anchor(1.0, 0.0);
	const FVector2D At(-96.0, 84.0);   // the disc's centre
	constexpr double Disc = 76.0;
	AddBox(Root, FLinearColor(0.13f, 0.13f, 0.14f, 0.9f), Anchor, At, FVector2D(300.0, 52.0), FVector2D(1.0, 0.5));
	Clock = AddText(Root, TEXT(""), MenuFont(16, true, 40), kWhite, Anchor, At + FVector2D(-280.0, 0.0), kLeft);
	UBorder* Round = AddBox(Root, FLinearColor::White, Anchor, At, FVector2D(Disc, Disc));
	Round->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Disc / 2));
	AddText(Root, TEXT("\xE121"), IconFont(30), FLinearColor(0.08f, 0.08f, 0.09f), Anchor, At, FVector2D(0.5, 0.5));   // a clock
	UpdateClock();
}

void USDTitleWidget::UpdateClock()
{
	// WED 3 DEC    21:34
	static const TCHAR* Days[] = {TEXT("MON"), TEXT("TUE"), TEXT("WED"), TEXT("THU"), TEXT("FRI"), TEXT("SAT"), TEXT("SUN")};
	static const TCHAR* Months[] = {TEXT("JAN"), TEXT("FEB"), TEXT("MAR"), TEXT("APR"), TEXT("MAY"), TEXT("JUN"),
		TEXT("JUL"), TEXT("AUG"), TEXT("SEP"), TEXT("OCT"), TEXT("NOV"), TEXT("DEC")};
	const FDateTime Now = FDateTime::Now();
	if (!Clock || Now.GetMinute() == ClockMinute)
	{
		return;
	}
	ClockMinute = Now.GetMinute();
	SetText(Clock, FString::Printf(TEXT("%s %d %s      %02d:%02d"), Days[int32(Now.GetDayOfWeek())], Now.GetDay(),
		Months[Now.GetMonth() - 1], Now.GetHour(), Now.GetMinute()));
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

void USDTitleWidget::BuildStory(UCanvasPanel* Root)
{
	// the left half: the character moving; the right: its name, how it fights, its story
	StoryPicture = AddImage(Root, nullptr, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D(1.0, 1.0), FVector2D::ZeroVector);
	if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(StoryPicture->Slot))
	{
		Slot->SetAnchors(FAnchors(0.f, 0.f, 0.5f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	}
	StoryParts.Add(StoryPicture);
	constexpr double X = 1040.0;
	StoryName = AddText(Root, TEXT(""), MenuFont(64, true, 20), kWhite, kTopLeft, FVector2D(X, 300.0), kLeft);
	StoryStyle = AddText(Root, TEXT(""), MenuFont(18, true, 200), kRed, kTopLeft, FVector2D(X, 362.0), kLeft);
	UBorder* Line = AddBox(Root, kRed, kTopLeft, FVector2D(X, 394.0), FVector2D(80.0, 3.0), kLeft);
	StoryText = AddText(Root, TEXT(""), MenuFont(21), FLinearColor(0.82f, 0.82f, 0.84f), kTopLeft, FVector2D(X, 424.0), FVector2D(0.0, 0.0));
	StoryText->SetAutoWrapText(true);
	StoryText->SetWrapTextAt(760.f);
	StoryText->SetLineHeightPercentage(1.25f);
	UTextBlock* Other = AddText(Root, TEXT("Up / Down   Other characters"), MenuFont(15), kGrey, kTopLeft, FVector2D(X, 760.0), kLeft);
	StoryParts.Append({StoryName, StoryStyle, Line, StoryText, Other});
}

void USDTitleWidget::SetStoryPicture(UTexture* Picture)
{
	if (StoryPicture && Picture)
	{
		StoryPicture->SetBrushResourceObject(Picture);
	}
}

void USDTitleWidget::ShowStory(int32 Card)
{
	if (!Cards.IsValidIndex(Card))
	{
		return;
	}
	ShowCard(Card);
	SetText(StoryName, Cards[Card].Name);
	SetText(StoryStyle, Cards[Card].Style.ToUpper());
	SetText(StoryText, Cards[Card].Story);
	ShowPage(EPage::Story);
	if (ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr)
	{
		GM->ShowStory(Card);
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

void USDTitleWidget::AddCharacterCard(const FString& Name, const FString& Intro, const FString& Style, const FString& Story, UTexture* Portrait)
{
	Cards.Add({Name, Intro, Style, Story, Portrait});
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
	ShowCard(CardShown < 0 ? 0 : CardShown);
	ShowPage(Page);   // (the card shows once there is one)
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
	UpdateClock();
	// the cards take turns, except while the cursor is on the card or a page is open
	CardTime += DeltaTime;
	if (Cards.Num() > 1 && CardTime > kCardSeconds && !bOnCard && Page == EPage::Menu)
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

void USDTitleWidget::ShowPage(EPage InPage)
{
	Page = InPage;
	SetText(Heading, Page == EPage::Help ? TEXT("How to Play") : Page == EPage::Story ? TEXT("Characters") : TEXT("SilhouetteDuel"));
	auto Show = [](UWidget* W, bool bShow) { if (W) W->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); };
	const bool bMenu = Page == EPage::Menu;
	Show(TabRow, bMenu);
	for (UTextBlock* T : Items) Show(T, bMenu);
	for (UTextBlock* T : IconGlyphs) Show(T, bMenu);
	for (UTextBlock* T : IconLabels) Show(T, bMenu);
	for (UBorder* B : IconBacks) Show(B, bMenu);
	for (UWidget* W : CardParts) Show(W, bMenu && Cards.Num() > 0);
	for (UBorder* B : CardDots) Show(B, bMenu);
	Show(About, Page != EPage::Story);
	for (UWidget* W : Help) Show(W, Page == EPage::Help);
	for (UWidget* W : StoryParts) Show(W, Page == EPage::Story);
	if (Page != EPage::Story)
	{
		if (ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr)
		{
			GM->ShowStory(-1);
		}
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
	FString Line;
	if (Page == EPage::Help) Line = TEXT("Back: the main menu.");
	else if (bOnCard && Cards.IsValidIndex(CardShown)) Line = FString::Printf(TEXT("%s: who they are and how they fight."), *Cards[CardShown].Name);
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
	if (Page == EPage::Help)
	{
		if (Input == ESDMenuInput::Back || Input == ESDMenuInput::Confirm)
		{
			ShowPage(EPage::Menu);
			return true;
		}
		return false;
	}
	if (Page == EPage::Story)
	{
		// up / down (or left / right): the other characters; back: the menu, the cursor still on the card
		const int32 N = Cards.Num();
		switch (Input)
		{
		case ESDMenuInput::Back: ShowPage(EPage::Menu); return true;
		case ESDMenuInput::Up:
		case ESDMenuInput::Left: ShowStory((CardShown + N - 1) % N); return true;
		case ESDMenuInput::Down:
		case ESDMenuInput::Right: ShowStory((CardShown + 1) % N); return true;
		default: return false;
		}
	}
	if (bOnCard)
	{
		// on the card: left to the icons, up to the list, right to the next character, confirm opens its page
		switch (Input)
		{
		case ESDMenuInput::Left: bOnCard = false; bOnIcons = true; Icon = kIconCount - 1; break;
		case ESDMenuInput::Up: bOnCard = false; bOnIcons = false; break;
		case ESDMenuInput::Right: if (Cards.Num() > 0) ShowCard((CardShown + 1) % Cards.Num()); break;
		case ESDMenuInput::Confirm: ShowStory(CardShown); return true;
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
	case EAction::HowToPlay: ShowPage(EPage::Help); break;
	case EAction::Quit: if (GM) GM->QuitGame(); break;
	default: break;
	}
}
