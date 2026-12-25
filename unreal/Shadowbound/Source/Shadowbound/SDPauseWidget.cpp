#include "SDPauseWidget.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "SDGameInstance.h"
#include "SDPauseMenu.h"
#include "SDGauntlet.h"
#include "SDStoryMode.h"

namespace
{
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	const FLinearColor kVeil(0.f, 0.f, 0.f, 0.62f);
	const FVector2D kTopLeft(0.0, 0.0);
	const FVector2D kLeft(0.0, 0.5);    // text hung by its left edge

	// one column on the left of the 1920 x 1080 frame
	constexpr double kColumn = 170.0;
	constexpr double kTitleY = 330.0;
	constexpr double kChoicesTop = 520.0;
	constexpr double kChoiceStep = 58.0;
	constexpr float kFadeIn = 0.18f;    // seconds (the world is stopped: the widget's own clock)

	enum EChoice : int32 { Resume, Options, Again, Leave, Title };
	const TCHAR* const kChoices[] = {TEXT("Resume"), TEXT("Settings"), TEXT("Restart Match"), TEXT("Character Select"), TEXT("Main Menu")};
}

void USDPauseWidget::Init(ASDPauseMenu* InMenu, const FString& InWho)
{
	Menu = InMenu;
	Who = InWho;
}

void USDPauseWidget::BuildLayout(UCanvasPanel* Root)
{
	// the stopped fight stays in sight, darkened (bigger than any window, so no edge shows)
	AddBox(Root, kVeil, FVector2D(0.5, 0.5), FVector2D(0.0, 0.0), FVector2D(6000.0, 4000.0));

	AddText(Root, TEXT("PAUSED"), MenuFont(76, true, 300), kWhite, kTopLeft, FVector2D(kColumn - 4.0, kTitleY), kLeft);
	AddBox(Root, kRed, kTopLeft, FVector2D(kColumn, kTitleY + 66.0), FVector2D(70.0, 4.0), kLeft);
	AddText(Root, Who, MenuFont(18, true, 300), kGrey, kTopLeft, FVector2D(kColumn, kTitleY + 108.0), kLeft);

	const USDStoryMode* Solo = USDStoryMode::Get(this);
	const bool bStory = Solo && Solo->IsOn();
	const USDGauntlet* Gauntlet = USDGauntlet::Get(this);
	const bool bRun = Gauntlet && Gauntlet->IsOn();
	for (int32 i = 0; i < int32(UE_ARRAY_COUNT(kChoices)); ++i)
	{
		if (i != Again || !(bRun || (bStory && Solo->IsLost())))   // (what is lost is lost: it is not begun again; nor is a fight of the gauntlet)
		{
			There.Add(i);
		}
	}
	for (int32 i = 0; i < There.Num(); ++i)
	{
		const double Y = kChoicesTop + i * kChoiceStep;
		ChoiceBars.Add(AddBox(Root, kRed, kTopLeft, FVector2D(kColumn, Y), FVector2D(5.0, 30.0), kLeft));
		Choices.Add(AddText(Root, There[i] != Leave ? kChoices[There[i]] : bStory ? TEXT("Back to the Story") : bRun ? TEXT("End the Run") : kChoices[Leave], MenuFont(28, true, 60), kWhite, kTopLeft, FVector2D(kColumn + 24.0, Y), kLeft));
	}
	Ask = AddText(Root, TEXT(""), MenuFont(17, true, 200), kRed, kTopLeft,
		FVector2D(kColumn + 24.0, kChoicesTop + There.Num() * kChoiceStep + 14.0), kLeft);

	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0), FVector2D(80.0, -36.0), FVector2D(0.0, 0.5)),
		TEXT("UP DOWN   CHOOSE          {A}   CONFIRM          {B}   RESUME"));
	Refresh();
	Root->SetRenderOpacity(0.f);
}

void USDPauseWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (RootPanel)
	{
		RootPanel->SetRenderOpacity(FMath::Clamp(Time / kFadeIn, 0.f, 1.f));
	}
}

void USDPauseWidget::Refresh()
{
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		SetTextColor(Choices[i], i == Choice ? kRed : kWhite);
		ChoiceBars[i]->SetBrushColor(i == Choice ? kRed : FLinearColor::Transparent);
	}
	SetText(Ask, Armed < 0 ? FString() : WithButtons(TEXT("PRESS {A} AGAIN TO LEAVE THE MATCH")));
}

void USDPauseWidget::Choose()
{
	ASDPauseMenu* M = Menu.Get();
	if (!M)
	{
		return;
	}
	if (Choice == 0)
	{
		M->Resume();
		return;
	}
	if (There[Choice] == Options)
	{
		M->OpenSettings();
		return;
	}
	// leaving the fight: only on the second press
	if (Armed != Choice)
	{
		Armed = Choice;
		Refresh();
		return;
	}
	switch (There[Choice])
	{
	case Again: M->Restart(); break;
	case Leave:
		if (const USDStoryMode* Solo = USDStoryMode::Get(this); Solo && Solo->IsOn())
		{
			USDGameInstance::Get(this)->TitlePage = TEXT("story");
			M->MainMenu();
			break;
		}
		if (const USDGauntlet* Gauntlet = USDGauntlet::Get(this); Gauntlet && Gauntlet->IsOn())
		{
			USDGameInstance::Get(this)->TitlePage = TEXT("gauntlet");
			M->MainMenu();
			break;
		}
		M->CharacterSelect();
		break;
	default: M->MainMenu(); break;
	}
}

bool USDPauseWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Up: Choice = (Choice + There.Num() - 1) % There.Num(); Armed = -1; break;
	case ESDMenuInput::Down: Choice = (Choice + 1) % There.Num(); Armed = -1; break;
	case ESDMenuInput::Confirm: Choose(); return true;
	case ESDMenuInput::Back:
		if (ASDPauseMenu* M = Menu.Get())
		{
			M->Resume();
		}
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
