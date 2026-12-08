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
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "SDTitleGameMode.h"

namespace
{
	// the game's name as it shows
	const TCHAR* kGameName = TEXT("Shadowbound");
	constexpr double kPressNameY = 165.0;     // the press screen's name: below the middle
	constexpr float kPressFadeOut = 0.3f;     // seconds for the press screen's words to go once it is left
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	const FVector2D kTopLeft(0.0, 0.0);
	const FVector2D kLeft(0.0, 0.5);    // text aligned by its left edge
	constexpr double kMargin = 90.0;
	constexpr double kIndent = 56.0;     // the tabs and the list start a little right of the heading
	constexpr double kItemsTop = 232.0;
	constexpr double kItemStep = 45.0;
	constexpr double kIconsY = 880.0;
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

	// the controls page. Controller: the pad (data/ui/pad.png, made by tools/make_pad_diagram.py) in the
	// middle, the shoulder buttons' uses beside it and four columns under it. Keyboard: the keys.
	// A button is named as the game draws its picture (AddButton): A B X Y, LB RB LT RT, LS, View, Menu,
	// Up Down Left Right (the d-pad); "LT+RT" is two buttons pressed together.
	struct FPadRow { const TCHAR* Button; const TCHAR* Text; };
	const FPadRow kPadLeft[] = {{TEXT("LT"), TEXT("Fatal Blow (with RT)")}, {TEXT("LB"), TEXT("Throw")}, {TEXT("View"), TEXT("Training: low health")}};
	const FPadRow kPadRight[] = {{TEXT("RT"), TEXT("Block")}, {TEXT("RB"), TEXT("Block")}, {TEXT("Menu"), TEXT("Pause")}};
	struct FPadColumn { const TCHAR* Title; TArray<FPadRow> Rows; };
	const FPadColumn kPadColumns[] = {
		{TEXT("Left stick"), {{TEXT("LS"), TEXT("Move, as the D-pad")}}},
		{TEXT("D-pad"), {{TEXT("Up"), TEXT("Jump")}, {TEXT("Down"), TEXT("Crouch")}, {TEXT("Left"), TEXT("Walk left")}, {TEXT("Right"), TEXT("Walk right")}}},
		{TEXT("Face buttons"), {{TEXT("Y"), TEXT("Back punch")}, {TEXT("X"), TEXT("Front punch")}, {TEXT("B"), TEXT("Back kick")}, {TEXT("A"), TEXT("Front kick")}}},
		{TEXT("Together"), {{TEXT("LT+RT"), TEXT("Fatal Blow")}, {TEXT("LB"), TEXT("Hold back: back throw")}, {TEXT("RT"), TEXT("In a special: stronger")}, {TEXT("Right+Right"), TEXT("Dash")}}},
	};
	constexpr double kPadWidth = 620.0;    // on screen; the picture is 1570 x 1180
	constexpr double kPadHeight = kPadWidth * 1180.0 / 1570.0;
	constexpr double kPadTop = 200.0;
	const TCHAR* kControlViews[] = {TEXT("Controller"), TEXT("Keyboard")};

	// the keyboard: what, which keys ("A / D": either)
	const TCHAR* kKeys[][2] = {
		{TEXT("Walk"), TEXT("A / D")},
		{TEXT("Jump / Crouch"), TEXT("W / S")},
		{TEXT("Front punch"), TEXT("U")},
		{TEXT("Back punch"), TEXT("I")},
		{TEXT("Front kick"), TEXT("J")},
		{TEXT("Back kick"), TEXT("K")},
		{TEXT("Block"), TEXT("L")},
		{TEXT("Throw"), TEXT("O")},
		{TEXT("Fatal Blow"), TEXT("P")},
	};
	// training only (the last two also View / Menu on the pad)
	const TCHAR* kTrainingKeys[][2] = {
		{TEXT("Dummy stands"), TEXT("7")},
		{TEXT("Dummy blocks"), TEXT("8")},
		{TEXT("Dummy crouches"), TEXT("9")},
		{TEXT("Low health"), TEXT("H")},
		{TEXT("Full meter"), TEXT("M")},
	};

	// How to Play: a page per rule, each with a demonstration on the left (ASDTitleGameMode::ShowDemo)
	struct FRulePage { const TCHAR* Title; const TCHAR* Text; const TCHAR* Demo; };
	const FRulePage kRules[] = {
		{TEXT("Win the Fight"),
		 TEXT("Take the other fighter's health down to nothing. Front punch, back punch, front kick and back kick each hit in their own way; press them one after another to string blows together."),
		 TEXT("attacks")},
		{TEXT("Block"),
		 TEXT("Hold Block to stop blows. A standing block stops high and mid attacks; crouch while you block to stop low and mid ones."),
		 TEXT("block")},
		{TEXT("Throw"),
		 TEXT("A throw goes straight through a block. Get close and press Throw to grab the other fighter; hold back as you press it to throw them the other way."),
		 TEXT("throw")},
		{TEXT("Special Moves and Meter"),
		 TEXT("A short motion of the stick and then a button makes a special move. Your meter fills as you hit, block and take blows; press Block during a special's wind-up to spend a bar on a stronger version."),
		 TEXT("specials")},
		{TEXT("Fatal Blow"),
		 TEXT("When your health falls below 30%, press LT + RT (P on the keyboard) for the Fatal Blow. Blows cannot stop it while it starts, and each fighter has only one."),
		 TEXT("fatal_blow")},
		{TEXT("Execution"),
		 TEXT("In the round that wins the match, a fighter with no health left stays on their feet, dazed, and EXECUTION is called. Wait a moment, then press X (J on the keyboard) to execute them."),
		 TEXT("fatality")},
	};
	constexpr int32 kRuleCount = UE_ARRAY_COUNT(kRules);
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

// a panel over the whole screen, inside Root
static UCanvasPanel* AddLayer(UWidgetTree* Tree, UCanvasPanel* Root)
{
	UCanvasPanel* Layer = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Layer);
	Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	Slot->SetOffsets(FMargin(0.f));
	return Layer;
}

void USDTitleWidget::BuildLayout(UCanvasPanel* Whole)
{
	MenuLayer = AddLayer(WidgetTree, Whole);
	PressLayer = AddLayer(WidgetTree, Whole);
	UCanvasPanel* Root = MenuLayer;
	Canvas = Root;
	Heading = AddText(Root, kGameName, MenuFont(34, true), kWhite, kTopLeft, FVector2D(kMargin, 78.0), kLeft);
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
	BuildControls(Root);
	BuildRules(Root);
	BuildStory(Root);

	BuildHints(Root);

	ShowTab(0);
	ShowPage(EPage::Menu);

	// the press screen: the name low in the middle (over the fighter's legs: its outline stands above it), the
	// prompt at the foot; nothing else
	AddText(PressLayer, FString(kGameName).ToUpper(), MenuFont(96, true, 320), kWhite, FVector2D(0.5, 0.5), FVector2D(0.0, kPressNameY));
	AddBox(PressLayer, kRed, FVector2D(0.5, 0.5), FVector2D(0.0, kPressNameY + 76.0), FVector2D(90.0, 3.0));
	PressPrompt = AddText(PressLayer, TEXT("PRESS ANY BUTTON"), MenuFont(20, true, 420), kWhite, FVector2D(0.5, 1.0), FVector2D(0.0, -110.0));
	PressLayer->SetVisibility(ESlateVisibility::Collapsed);
	// black over everything for the cut from it to the menu (larger than any screen)
	Blackout = AddBox(Whole, FLinearColor::Black, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(8000.0, 8000.0));
	SetBlackout(0.f);
	Whole->SetRenderOpacity(0.f);
}

void USDTitleWidget::ShowPressScreen()
{
	bPress = true;
	PressTime = 0.f;
	MenuShown = 0.f;
	PressGone = 0.f;
	if (PressLayer)
	{
		PressLayer->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void USDTitleWidget::LeavePressScreen(float MenuDelay)
{
	bPress = false;
	MenuWait = MenuDelay;
}

void USDTitleWidget::SetBlackout(float Alpha)
{
	if (Blackout)
	{
		Blackout->SetRenderOpacity(Alpha);
		Blackout->SetVisibility(Alpha > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void USDTitleWidget::BuildTabs(UCanvasPanel* Root)
{
	TabRow = AddTabRow(Root, TArray<const TCHAR*>(kTabNames, kTabCount), TabLabels, TabLines);
}

UWidget* USDTitleWidget::AddTabRow(UCanvasPanel* Root, const TArray<const TCHAR*>& Names, TArray<TObjectPtr<UTextBlock>>& Labels,
	TArray<TObjectPtr<UBorder>>& Lines)
{
	// LB | Versus | Practice | Learn | RB in a row that sizes itself; a red line under the chosen tab
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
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
	for (int32 t = 0; t < Names.Num(); ++t)
	{
		if (t > 0)
		{
			Divider();
		}
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(FText::FromString(Names[t]));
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
		Labels.Add(Label);
		Lines.Add(Line);
	}
	Key(TEXT("RB"));
	return Row;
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
	// the left half: the character moving (on the stage, behind the menu); the right: its name, how it
	// fights, its story, over a shade
	constexpr double X = 1040.0;
	for (UWidget* W : AddRightShade(Root, 760.0, 420.0, 0.6f)) StoryParts.Add(W);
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

double USDTitleWidget::AddButton(UCanvasPanel* Root, TArray<TObjectPtr<UWidget>>& Into, const FString& Button, const FVector2D& At)
{
	// a pad button's picture, its left edge at At (centred up and down); returns how wide it is.
	// "LT+RT": the two side by side with a plus between.
	const FLinearColor Line(0.85f, 0.85f, 0.87f);
	const FVector2D Centre(0.5, 0.5);
	TArray<FString> Parts;
	Button.ParseIntoArray(Parts, TEXT("+"));
	if (Parts.Num() > 1)
	{
		double X = 0.0;
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			if (i > 0)
			{
				Into.Add(AddText(Root, TEXT("+"), MenuFont(16, true), kGrey, kTopLeft, At + FVector2D(X + 9.0, 0.0)));
				X += 18.0;
			}
			X += AddButton(Root, Into, Parts[i], At + FVector2D(X, 0.0));
		}
		return X;
	}
	auto Box = [&](double W, double H, const FLinearColor& Fill, float Radius, float Outline)
	{
		UBorder* B = AddBox(Root, FLinearColor::White, kTopLeft, At + FVector2D(W / 2, 0.0), FVector2D(W, H));
		B->SetBrush(FSlateRoundedBoxBrush(Fill, Radius, Line, Outline));
		Into.Add(B);
	};
	auto Label = [&](const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Colour, double W)
	{
		Into.Add(AddText(Root, Text, Font, Colour, kTopLeft, At + FVector2D(W / 2, 0.0)));
	};
	// the face buttons: a disc in the button's colour, its letter dark
	static const TMap<FString, FLinearColor> Face = {
		{TEXT("A"), FLinearColor(0.37f, 0.67f, 0.31f)}, {TEXT("B"), FLinearColor(0.78f, 0.24f, 0.22f)},
		{TEXT("X"), FLinearColor(0.24f, 0.47f, 0.78f)}, {TEXT("Y"), FLinearColor(0.84f, 0.69f, 0.24f)}};
	// the d-pad's directions and view / menu: a pictogram of Segoe Fluent Icons
	static const TMap<FString, const TCHAR*> Glyph = {
		{TEXT("Up"), TEXT("\xE70E")}, {TEXT("Down"), TEXT("\xE70D")}, {TEXT("Left"), TEXT("\xE76B")}, {TEXT("Right"), TEXT("\xE76C")},
		{TEXT("View"), TEXT("\xE8C8")}, {TEXT("Menu"), TEXT("\xE700")}};
	constexpr double Round = 30.0;
	if (const FLinearColor* Colour = Face.Find(Button))
	{
		UBorder* B = AddBox(Root, FLinearColor::White, kTopLeft, At + FVector2D(Round / 2, 0.0), FVector2D(Round, Round));
		B->SetBrush(FSlateRoundedBoxBrush(*Colour, Round / 2));
		Into.Add(B);
		Label(Button, MenuFont(15, true), FLinearColor(0.05f, 0.05f, 0.06f), Round);
		return Round;
	}
	if (const TCHAR* const* G = Glyph.Find(Button))
	{
		const bool bPad = !Button.Equals(TEXT("View")) && !Button.Equals(TEXT("Menu"));
		Box(Round, Round, FLinearColor::Transparent, bPad ? 5.f : Round / 2, 1.5f);
		Label(*G, IconFont(bPad ? 13 : 12), Line, Round);
		return Round;
	}
	if (Button.Equals(TEXT("LS")) || Button.Equals(TEXT("RS")))
	{
		Box(Round, Round, FLinearColor::Transparent, Round / 2, 1.5f);
		Label(Button.Left(1), MenuFont(14, true), Line, Round);
		return Round;
	}
	// a shoulder button: a rounded cap with its name
	constexpr double Wide = 42.0;
	Box(Wide, 26.0, FLinearColor::Transparent, 6.f, 1.5f);
	Label(Button, MenuFont(13, true), Line, Wide);
	return Wide;
}

void USDTitleWidget::BuildControls(UCanvasPanel* Root)
{
	// two views, Controller and Keyboard, as tabs under the heading
	ControlTabRow = AddTabRow(Root, TArray<const TCHAR*>(kControlViews, UE_ARRAY_COUNT(kControlViews)), ControlTabLabels, ControlTabLines);

	// the pad in the middle
	const double PadLeft = 960.0 - kPadWidth / 2;
	PadPicture = FImageUtils::ImportFileAsTexture2D(FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data/ui/pad.png"));
	if (PadPicture)
	{
		Controls.Add(AddImage(Root, PadPicture, kTopLeft, FVector2D(PadLeft, kPadTop), FVector2D(kPadWidth, kPadHeight), kTopLeft));
	}
	// the shoulder buttons and view / menu beside it: on the left, the use and then the button (next to the
	// pad); on the right, the button and then the use
	constexpr double Gap = 34.0;     // between the pad and the buttons' pictures
	constexpr double RowStep = 52.0;
	for (int32 r = 0; r < UE_ARRAY_COUNT(kPadLeft); ++r)
	{
		const double Y = kPadTop + 22.0 + r * RowStep;
		const double ButtonLeft = PadLeft - Gap - 42.0;
		AddButton(Root, Controls, kPadLeft[r].Button, FVector2D(ButtonLeft, Y));
		Controls.Add(AddText(Root, kPadLeft[r].Text, MenuFont(18), kWhite, kTopLeft, FVector2D(ButtonLeft - 16.0, Y), FVector2D(1.0, 0.5)));
		const double RightLeft = PadLeft + kPadWidth + Gap;
		const double W = AddButton(Root, Controls, kPadRight[r].Button, FVector2D(RightLeft, Y));
		Controls.Add(AddText(Root, kPadRight[r].Text, MenuFont(18), kWhite, kTopLeft, FVector2D(RightLeft + W + 16.0, Y), kLeft));
	}
	// four columns under it: a heading with its button, a line, a row per use
	constexpr double ColumnWidth = 360.0;
	constexpr double ColumnsTop = kPadTop + kPadHeight + 60.0;
	const double ColumnsLeft = 960.0 - ColumnWidth * UE_ARRAY_COUNT(kPadColumns) / 2 + 20.0;
	for (int32 c = 0; c < UE_ARRAY_COUNT(kPadColumns); ++c)
	{
		const FPadColumn& Column = kPadColumns[c];
		const double X = ColumnsLeft + c * ColumnWidth;
		Controls.Add(AddText(Root, Column.Title, MenuFont(17, true, 40), kGrey, kTopLeft, FVector2D(X, ColumnsTop), kLeft));
		Controls.Add(AddBox(Root, FLinearColor(1.f, 1.f, 1.f, 0.25f), kTopLeft, FVector2D(X, ColumnsTop + 22.0), FVector2D(ColumnWidth - 50.0, 1.0), kLeft));
		for (int32 r = 0; r < Column.Rows.Num(); ++r)
		{
			const double Y = ColumnsTop + 58.0 + r * 44.0;
			const double W = AddButton(Root, Controls, Column.Rows[r].Button, FVector2D(X, Y));
			Controls.Add(AddText(Root, Column.Rows[r].Text, MenuFont(17), kWhite, kTopLeft, FVector2D(X + W + 14.0, Y), kLeft));
		}
	}

	// the keyboard: two tables side by side, each key on a cap
	const FLinearColor Line(0.85f, 0.85f, 0.87f);
	auto Table = [&](const TCHAR* Title, const TCHAR* (*Rows)[2], int32 Count, double X)
	{
		double Y = 250.0;
		KeyParts.Add(AddText(Root, Title, MenuFont(17, true, 40), kGrey, kTopLeft, FVector2D(X, Y), kLeft));
		KeyParts.Add(AddBox(Root, FLinearColor(1.f, 1.f, 1.f, 0.25f), kTopLeft, FVector2D(X, Y + 22.0), FVector2D(420.0, 1.0), kLeft));
		Y += 64.0;
		for (int32 r = 0; r < Count; ++r, Y += 50.0)
		{
			KeyParts.Add(AddText(Root, Rows[r][0], MenuFont(19), kWhite, kTopLeft, FVector2D(X, Y), kLeft));
			TArray<FString> Keys;
			FString(Rows[r][1]).ParseIntoArray(Keys, TEXT(" / "));
			double KeyX = X + 300.0;
			for (int32 k = 0; k < Keys.Num(); ++k)
			{
				if (k > 0)
				{
					KeyParts.Add(AddText(Root, TEXT("/"), MenuFont(17), kGrey, kTopLeft, FVector2D(KeyX + 10.0, Y)));
					KeyX += 20.0;
				}
				UBorder* Cap = AddBox(Root, FLinearColor::White, kTopLeft, FVector2D(KeyX + 18.0, Y), FVector2D(36.0, 34.0));
				Cap->SetBrush(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.06f), 5.f, Line, 1.5f));
				KeyParts.Add(Cap);
				KeyParts.Add(AddText(Root, Keys[k], MenuFont(16, true), Line, kTopLeft, FVector2D(KeyX + 18.0, Y)));
				KeyX += 36.0;
			}
		}
	};
	Table(TEXT("Fight"), kKeys, UE_ARRAY_COUNT(kKeys), 450.0);
	Table(TEXT("Training"), kTrainingKeys, UE_ARRAY_COUNT(kTrainingKeys), 1050.0);
}

void USDTitleWidget::ShowControlView(int32 View)
{
	ControlView = (View + UE_ARRAY_COUNT(kControlViews)) % UE_ARRAY_COUNT(kControlViews);
	for (int32 t = 0; t < ControlTabLabels.Num(); ++t)
	{
		ControlTabLabels[t]->SetColorAndOpacity(FSlateColor(t == ControlView ? kWhite : kGrey));
		ControlTabLines[t]->SetBrushColor(t == ControlView ? kRed : FLinearColor::Transparent);
	}
	if (Page != EPage::Controls)
	{
		ShowPage(EPage::Controls);
	}
	else
	{
		ShowPage(Page);   // which view's parts show
	}
}

void USDTitleWidget::BuildRules(UCanvasPanel* Root)
{
	// the left half shows the demonstration (on the stage, behind the menu); the right: the rule, over a shade
	constexpr double X = 1040.0;
	for (UWidget* W : AddRightShade(Root, 760.0, 420.0, 0.6f)) RuleParts.Add(W);
	RuleNumber = AddText(Root, TEXT(""), MenuFont(18, true, 100), kGrey, kTopLeft, FVector2D(X, 250.0), kLeft);
	RuleTitle = AddText(Root, TEXT(""), MenuFont(56, true, 20), kWhite, kTopLeft, FVector2D(X, 304.0), kLeft);
	UBorder* Line = AddBox(Root, kRed, kTopLeft, FVector2D(X, 352.0), FVector2D(80.0, 3.0), kLeft);
	RuleText = AddText(Root, TEXT(""), MenuFont(21), FLinearColor(0.82f, 0.82f, 0.84f), kTopLeft, FVector2D(X, 382.0), FVector2D(0.0, 0.0));
	RuleText->SetAutoWrapText(true);
	RuleText->SetWrapTextAt(760.f);
	RuleText->SetLineHeightPercentage(1.25f);
	UTextBlock* Turn = AddText(Root, TEXT("Left / Right   Page"), MenuFont(15), kGrey, kTopLeft, FVector2D(X, 760.0), kLeft);
	RuleParts.Append({RuleNumber, RuleTitle, Line, RuleText, Turn});
	// one dot per page
	for (int32 i = 0; i < kRuleCount; ++i)
	{
		UBorder* Dot = AddBox(Root, kGrey, kTopLeft, FVector2D(X + 4.0 + i * 18.0, 720.0), FVector2D(8.0, 8.0));
		Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
		RuleDots.Add(Dot);
		RuleParts.Add(Dot);
	}
}

void USDTitleWidget::OpenPageForTest(const FString& Name)
{
	if (Name.StartsWith(TEXT("controls")))
	{
		ShowControlView(Name.EndsWith(TEXT("keys")) ? 1 : 0);   // "controls" or "controlskeys"
	}
	else if (Name.StartsWith(TEXT("rules")))
	{
		ShowRules(FCString::Atoi(*Name.RightChop(5)));
	}
}

void USDTitleWidget::ShowRules(int32 InRule)
{
	Rule = FMath::Clamp(InRule, 0, kRuleCount - 1);
	SetText(RuleNumber, FString::Printf(TEXT("%d / %d"), Rule + 1, kRuleCount));
	SetText(RuleTitle, kRules[Rule].Title);
	SetText(RuleText, kRules[Rule].Text);
	for (int32 i = 0; i < RuleDots.Num(); ++i)
	{
		RuleDots[i]->SetBrushColor(i == Rule ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.3f));
	}
	if (Page != EPage::Rules)
	{
		ShowPage(EPage::Rules);
	}
	if (ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr)
	{
		GM->ShowDemo(kRules[Rule].Demo);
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
	// the press screen: the prompt breathes; once left, its words fade, and the menu comes in after a while
	if (bPress)
	{
		PressTime += DeltaTime;
	}
	else
	{
		MenuWait -= DeltaTime;
		PressGone = FMath::Min(1.f, PressGone + DeltaTime / kPressFadeOut);
	}

	MenuShown = bPress || MenuWait > 0.f ? 0.f : FMath::Min(1.f, MenuShown + DeltaTime / 0.5f);
	if (MenuLayer && PressLayer)
	{
		const float Ease = FMath::SmoothStep(0.f, 1.f, MenuShown);
		MenuLayer->SetRenderOpacity(Ease);
		// (hidden outright while it cannot be seen: the round outlines of the buttons' pictures ignore the fade)
		MenuLayer->SetVisibility(Ease > 0.01f ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
		PressLayer->SetRenderOpacity(1.f - FMath::SmoothStep(0.f, 1.f, PressGone));
		if (PressLayer->GetVisibility() != ESlateVisibility::Collapsed && PressGone >= 1.f)
		{
			PressLayer->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (PressPrompt)
	{
		PressPrompt->SetRenderOpacity(0.35f + 0.65f * (0.5f + 0.5f * FMath::Cos(PressTime * 2.6f)));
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
	SetText(Heading, Page == EPage::Controls ? TEXT("Controls") : Page == EPage::Rules ? TEXT("How to Play")
		: Page == EPage::Story ? TEXT("Characters") : kGameName);
	auto Show = [](UWidget* W, bool bShow) { if (W) W->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); };
	const bool bMenu = Page == EPage::Menu;
	Show(TabRow, bMenu);
	for (UTextBlock* T : Items) Show(T, bMenu);
	for (UTextBlock* T : IconGlyphs) Show(T, bMenu);
	for (UTextBlock* T : IconLabels) Show(T, bMenu);
	for (UBorder* B : IconBacks) Show(B, bMenu);
	for (UWidget* W : CardParts) Show(W, bMenu && Cards.Num() > 0);
	for (UBorder* B : CardDots) Show(B, bMenu);
	Show(ControlTabRow, Page == EPage::Controls);
	for (UWidget* W : Controls) Show(W, Page == EPage::Controls && ControlView == 0);
	for (UWidget* W : KeyParts) Show(W, Page == EPage::Controls && ControlView == 1);
	for (UWidget* W : StoryParts) Show(W, Page == EPage::Story);
	for (UWidget* W : RuleParts) Show(W, Page == EPage::Rules);
	// behind a page the stage blurs; its fighters show only on the character page and How to Play
	if (ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr)
	{
		GM->SetPageOpen(Page != EPage::Menu);
		if (Page != EPage::Story && Page != EPage::Rules)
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
}

bool USDTitleWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	// the press screen takes no menu buttons (any key leaves it: ASDTitleGameMode), nor does the menu as it fades in
	if (bPress || MenuShown < 0.6f)
	{
		return true;
	}
	if (Time < 0.4f)
	{
		return false;
	}
	if (Page == EPage::Controls)
	{
		// left / right (or LB / RB): Controller and Keyboard; back or confirm: the menu
		switch (Input)
		{
		case ESDMenuInput::Back:
		case ESDMenuInput::Confirm: ShowPage(EPage::Menu); return true;
		case ESDMenuInput::Left:
		case ESDMenuInput::PrevTab: ShowControlView(ControlView - 1); return true;
		case ESDMenuInput::Right:
		case ESDMenuInput::NextTab: ShowControlView(ControlView + 1); return true;
		default: return false;
		}
	}
	if (Page == EPage::Rules)
	{
		// left / right (or up / down): the pages; confirm: the next one; back: the menu
		switch (Input)
		{
		case ESDMenuInput::Back: ShowPage(EPage::Menu); return true;
		case ESDMenuInput::Up:
		case ESDMenuInput::Left: if (Rule > 0) ShowRules(Rule - 1); return true;
		case ESDMenuInput::Down:
		case ESDMenuInput::Right:
		case ESDMenuInput::Confirm:
			if (Rule < kRuleCount - 1) ShowRules(Rule + 1);
			else if (Input == ESDMenuInput::Confirm) ShowPage(EPage::Menu);   // past the last page: done
			return true;
		default: return false;
		}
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
		Run(bOnIcons ? (Icon == 0 ? EAction::Controls : EAction::Quit) : EAction(TabEntries()[Tab][Item].Get<1>()));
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
	case EAction::HowToPlay: ShowRules(0); break;
	case EAction::Controls: ShowControlView(0); break;
	case EAction::Quit: if (GM) GM->QuitGame(); break;
	default: break;
	}
}
