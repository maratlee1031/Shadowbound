#include "SDProfilePage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "SDGameInstance.h"
#include "SDProfile.h"
#include "SDProfileSheet.h"
#include "SDSettings.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kTop = 150.0;
	constexpr double kButtonHigh = 48.0;
	constexpr double kButtonStep = 58.0;
	const TCHAR* kButtons[] = {TEXT("Change name"), TEXT("Change picture")};
	const TCHAR* kIcons[] = {TEXT("\xE70F"), TEXT("\xE722")};   // a pencil, a camera
	constexpr int32 kButtonCount = UE_ARRAY_COUNT(kButtons);
}

void USDProfilePage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.45f), kTopLeft, FVector2D(960.0, 540.0), FVector2D(8000.0, 4000.0));
	Sheet = WidgetTree->ConstructWidget<USDProfileSheet>(USDProfileSheet::StaticClass());
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		Sheet->Init(GI->GetRoster());
	}
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Sheet);
	Slot->SetPosition(FVector2D(kMargin + kIndent, kTop));
	Slot->SetSize(FVector2D(USDProfileSheet::kWidth, USDProfileSheet::kHeight));
	for (int32 b = 0; b < kButtonCount; ++b)
	{
		const FVector2D At(kMargin + kIndent + 28.0, kTop + USDProfileSheet::kButtonsTop + b * kButtonStep);
		Buttons.Add(AddBox(Root, kDeepRed, kTopLeft, At, FVector2D(USDProfileSheet::kLeftWidth - 56.0, kButtonHigh), kTopLeft));
		Icons.Add(AddText(Root, kIcons[b], IconFont(17), kWhite, kTopLeft, At + FVector2D(30.0, kButtonHigh / 2)));
		Labels.Add(AddText(Root, kButtons[b], MenuFont(19, true), kWhite, kTopLeft, At + FVector2D(58.0, kButtonHigh / 2 - 1.0), kLeft));
	}
}

void USDProfilePage::OnOpened()
{
	Sheet->Begin();
	Refresh();
}

void USDProfilePage::Update(float DeltaTime, bool bOpen)
{
	if (bOpen)
	{
		Sheet->Advance(DeltaTime);
	}
}

void USDProfilePage::Refresh()
{
	if (USDProfile* Profile = USDProfile::Get(this))
	{
		Sheet->Show(Profile->Record(), FSDSettings::Get().Called(FSDSettings::kMe), Profile->Face());
	}
	for (int32 b = 0; b < kButtonCount; ++b)
	{
		const bool bChosen = b == Row;
		Buttons[b]->SetBrushColor(bChosen ? kDeepRed : FLinearColor(1.f, 1.f, 1.f, 0.07f));
		SetTextColor(Labels[b], bChosen ? kWhite : FLinearColor(0.75f, 0.75f, 0.77f));
		SetTextColor(Icons[b], bChosen ? kWhite : kGrey);
	}
}

bool USDProfilePage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Up: Row = FMath::Max(0, Row - 1); break;
	case ESDMenuInput::Down: Row = FMath::Min(kButtonCount - 1, Row + 1); break;
	case ESDMenuInput::Confirm:
		if (TitleScreen && Row == 0) TitleScreen->OpenName();
		else if (TitleScreen) TitleScreen->OpenPicture();
		return true;
	case ESDMenuInput::Back:
		if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
