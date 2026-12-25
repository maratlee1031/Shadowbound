#include "SDTitleWidget.h"
#include "SDSounds.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "SDAskPage.h"
#include "SDControlsPage.h"
#include "SDSettings.h"
#include "SDSettingsPage.h"
#include "SDSidesPage.h"
#include "SDOnlinePage.h"
#include "SDPadsPage.h"
#include "SDStoryPage.h"
#include "SDTitleGameMode.h"
#include "SDTitleMenuPage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kPressNameY = 165.0;     // the press screen's name: below the middle
	constexpr float kPressFadeOut = 0.3f;     // seconds for the press screen's words to go once it is left
	constexpr float kFadeIn = 1.2f;
}

// Widget over the whole of Root
static void FillPanel(UCanvasPanel* Root, UWidget* Widget)
{
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Widget);
	Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	Slot->SetOffsets(FMargin(0.f));
}

// a panel over the whole screen, inside Root
static UCanvasPanel* AddLayer(UWidgetTree* Tree, UCanvasPanel* Root)
{
	UCanvasPanel* Layer = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	FillPanel(Root, Layer);
	return Layer;
}

template <class T>
T* USDTitleWidget::AddPage(UCanvasPanel* Layer)
{
	T* Page = WidgetTree->ConstructWidget<T>(T::StaticClass());
	Page->SetTitleScreen(this);
	Page->BuildNow();   // (its widgets are needed before the screen is first shown)
	FillPanel(Layer, Page);
	Pages.Add(Page);
	return Page;
}

void USDTitleWidget::BuildLayout(UCanvasPanel* Whole)
{
	MenuLayer = AddLayer(WidgetTree, Whole);
	PressLayer = AddLayer(WidgetTree, Whole);
	UCanvasPanel* Root = MenuLayer;
	Heading = AddText(Root, kGameName, MenuFont(34, true), kWhite, kTopLeft, FVector2D(kMargin, 78.0), kLeft);
	MenuPage = AddPage<USDTitleMenuPage>(Root);
	BuildClock(Root);
	ControlsPage = AddPage<USDControlsPage>(Root);
	SettingsPage = AddPage<USDSettingsPage>(Root);
	PadsPage = AddPage<USDPadsPage>(Root);
	SidesPage = AddPage<USDSidesPage>(Root);
	StoryPage = AddPage<USDStoryPage>(Root);
	EndlessPage = AddPage<USDEndlessPage>(Root);
	OnlinePage = AddPage<USDOnlinePage>(Root);
	AskPage = AddPage<USDAskPage>(Root);
	BuildHints(Root);
	OpenPage(MenuPage);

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

void USDTitleWidget::OpenPage(USDTitlePage* Page)
{
	Current = Page;
	SetText(Heading, Page->Heading());
	for (USDTitlePage* P : Pages)
	{
		P->SetVisibility(P == Page ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	// behind a page the stage blurs
	if (ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr)
	{
		GM->SetPageOpen(Page != MenuPage);
	}
	Page->OnOpened();
}

void USDTitleWidget::ShowMenu()
{
	OpenPage(MenuPage);
}

void USDTitleWidget::OpenControls(int32 View)
{
	ControlsPage->ShowView(View);
	OpenPage(ControlsPage);
}

void USDTitleWidget::OpenSettings()
{
	OpenPage(SettingsPage);
}

void USDTitleWidget::OpenPads()
{
	OpenPage(PadsPage);
}

void USDTitleWidget::OpenSides()
{
	OpenPage(SidesPage);
}

void USDTitleWidget::OpenStory()
{
	OpenPage(StoryPage);
}

void USDTitleWidget::OpenOnline()
{
	OpenPage(OnlinePage);
}

void USDTitleWidget::OpenEndless()
{
	OpenPage(EndlessPage);
}

void USDTitleWidget::AskToQuit()
{
	AskPage->Ask(TEXT("Leave the game?"), TEXT(""), TEXT("Stay"), [this] { ShowMenu(); }, TEXT("Quit"), [this]
	{
		if (ASDTitleGameMode* GM = GetWorld()->GetAuthGameMode<ASDTitleGameMode>()) GM->QuitGame();
	});
	OpenPage(AskPage);
}

void USDTitleWidget::OfferTutorial()
{
	auto Begin = [this]
	{
		FSDSettings::Get().SetTutorialOffered();
		if (ASDTitleGameMode* GM = GetWorld()->GetAuthGameMode<ASDTitleGameMode>()) GM->StartTutorial();
	};
	auto Skip = [this]
	{
		FSDSettings::Get().SetTutorialOffered();
		ShowMenu();
	};
	AskPage->Ask(TEXT("New to fighting games?"), TEXT("Learn to move, attack and block in two minutes. It is always there under Learn."), TEXT("Teach me"), Begin, TEXT("Skip"), Skip);
	OpenPage(AskPage);
}

void USDTitleWidget::OpenPageForTest(const FString& Name)
{
	if (Name.StartsWith(TEXT("controls")))
	{
		OpenControls(Name.EndsWith(TEXT("keys")) ? USDControlsPage::kFirstKeys : FCString::Atoi(*Name.RightChop(8)));   // "controls", "controls1" .. or "controlskeys"
	}
	else if (Name == TEXT("settings"))
	{
		OpenSettings();
	}
	else if (Name == TEXT("pads"))
	{
		OpenPads();
	}
	else if (Name == TEXT("sides"))
	{
		OpenSides();
	}
	else if (Name == TEXT("story"))
	{
		OpenStory();
	}
	else if (Name == TEXT("online"))
	{
		OpenOnline();
	}
	else if (Name == TEXT("endless"))
	{
		OpenEndless();
	}
	else if (Name == TEXT("quit"))
	{
		AskToQuit();
	}
	else if (Name == TEXT("tutorial"))
	{
		OfferTutorial();
	}
}

bool USDTitleWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	// the press screen takes no menu buttons (any key leaves it: ASDTitleGameMode), nor does the menu as it fades in
	if (bPress || MenuShown < 0.6f || Time < 0.4f)
	{
		return false;   // (not there yet)
	}
	return Current && Current->OnMenuInput(Player, Input);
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
	USDSounds::Play(this, TEXT("ui_pick"));
	if (!FSDSettings::Get().HasOfferedTutorial())
	{
		OfferTutorial();   // (the very first start)
	}
}

void USDTitleWidget::SetBlackout(float Alpha)
{
	if (Blackout)
	{
		Blackout->SetRenderOpacity(Alpha);
		Blackout->SetVisibility(Alpha > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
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
	// the buttons, as round pad buttons (A, B) and key caps (LB / RB), each with what it does. All of them filled: a brush's
	// outline does not fade with the panels it lies in, and two empty rings stood on the black screen on the way to the menu
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row);
	RowSlot->SetAnchors(FAnchors(0.f, 1.f));
	RowSlot->SetPosition(FVector2D(kMargin, -52.0));
	RowSlot->SetAlignment(kLeft);
	RowSlot->SetAutoSize(true);
	auto Button = [this, Row](const TCHAR* Name, bool bRound)
	{
		UBorder* Cap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Cap->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.7f, 0.7f, 0.72f), bRound ? 13.f : 3.f));
		Cap->SetPadding(bRound ? FMargin(8.f, 0.f) : FMargin(6.f, 1.f));
		Cap->SetHorizontalAlignment(HAlign_Center);
		Cap->SetVerticalAlignment(VAlign_Center);
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Name));
		T->SetFont(MenuFont(bRound ? 13 : 11, true));
		T->SetColorAndOpacity(FSlateColor(FLinearColor(0.05f, 0.05f, 0.06f)));
		Cap->SetContent(T);
		AddHint(T, Name);
		UWidget* Shown = Cap;
		if (bRound)
		{
			// a circle: the cap kept square
			USizeBox* Square = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Square->SetMinDesiredWidth(26.f);   // (a key's name is wider)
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
	Button(TEXT("{A}"), true);
	Label(TEXT("Confirm"));
	Button(TEXT("{B}"), true);
	Label(TEXT("Back"));
	Button(TEXT("{LB}"), false);
	Button(TEXT("{RB}"), false);
	Label(TEXT("Tabs"));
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
	for (USDTitlePage* Page : Pages)
	{
		Page->Update(DeltaTime, Page == Current);
	}
}
