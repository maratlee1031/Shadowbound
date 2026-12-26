#include "SDProfilePage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "SDFriends.h"
#include "SDGameInstance.h"
#include "SDLeaderboard.h"
#include "SDProfile.h"
#include "SDProfileSheet.h"
#include "SDSettings.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kFootY = 900.0, kButtonHigh = 62.0, kBetween = 12.0;
	enum { Friends, Trophies, Leaderboard, Name, Picture, kButtonCount };
	const TCHAR* kButtons[kButtonCount] = {TEXT("Friends"), TEXT("Trophies"), TEXT("Leaderboard"), TEXT("Change name"), TEXT("Change picture")};
	const TCHAR* kIcons[kButtonCount] = {TEXT("\xE716"), TEXT("\xE734"), TEXT("\xE8FD"), TEXT("\xE70F"), TEXT("\xE722")};   // people, a star, a list, a pencil, a camera
	constexpr double kButtonWide = (1920.0 - 2 * kMargin - 40.0 - (kButtonCount - 1) * kBetween) / kButtonCount;
}

void USDProfilePage::BuildLayout(UCanvasPanel* Root)
{
	Sheet = WidgetTree->ConstructWidget<USDProfileSheet>(USDProfileSheet::StaticClass());
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		Sheet->Init(GI->GetRoster());
	}
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Sheet);
	Slot->SetPosition(FVector2D::ZeroVector);
	Slot->SetSize(FVector2D(USDProfileSheet::kWidth, USDProfileSheet::kHeight));
	for (int32 b = 0; b < kButtonCount; ++b)
	{
		const FVector2D At(kMargin + b * (kButtonWide + kBetween), kFootY);
		Buttons.Add(AddBox(Root, kRed, kTopLeft, At, FVector2D(kButtonWide, kButtonHigh), kTopLeft));
		Icons.Add(AddText(Root, kIcons[b], IconFont(18), kWhite, kTopLeft, At + FVector2D(32.0, kButtonHigh / 2)));
		Labels.Add(AddText(Root, kButtons[b], MenuFont(19, true), kWhite, kTopLeft, At + FVector2D(60.0, kButtonHigh / 2 - 1.0), kLeft));
		Values.Add(AddText(Root, TEXT(""), MenuFont(17, true), kGrey, kTopLeft, At + FVector2D(kButtonWide - 20.0, kButtonHigh / 2 - 1.0), FVector2D(1.0, 0.5)));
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
		Refresh();
	}
}

void USDProfilePage::Refresh()
{
	FString Shown[kButtonCount];
	if (USDProfile* Profile = USDProfile::Get(this))
	{
		Sheet->Show(Profile->Record(), FSDSettings::Get().Called(FSDSettings::kMe), Profile->Face());
		Shown[Trophies] = FString::Printf(TEXT("%d / %d"), sd::story::trophiesWon(Profile->Record()), int32(sd::story::trophies().size()));
	}
	if (const USDLeaderboard* Board = USDLeaderboard::Get(this))
	{
		const int32 Place = Board->Lines().placeOf(Board->Mine());
		Shown[Leaderboard] = Place ? FString::Printf(TEXT("No. %d"), Place) : FString();
	}
	if (const USDFriends* All = USDFriends::Get(this))
	{
		const int32 Asking = All->Asking(), Many = int32(All->Shown().size()) - Asking;
		Shown[Friends] = Asking ? FString::Printf(TEXT("%d new"), Asking) : FString::FromInt(Many);
	}
	for (int32 b = 0; b < kButtonCount; ++b)
	{
		const bool bChosen = b == Row;
		Buttons[b]->SetBrushColor(bChosen ? kDeepRed : FLinearColor(1.f, 1.f, 1.f, 0.08f));
		SetTextColor(Labels[b], bChosen ? kWhite : FLinearColor(0.75f, 0.75f, 0.77f));
		SetTextColor(Icons[b], bChosen ? kWhite : kGrey);
		SetText(Values[b], Shown[b]);
		SetTextColor(Values[b], bChosen ? kWhite : kGrey);
	}
}

bool USDProfilePage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Left: Row = (Row + kButtonCount - 1) % kButtonCount; break;
	case ESDMenuInput::Right: Row = (Row + 1) % kButtonCount; break;
	case ESDMenuInput::Confirm:
		if (!TitleScreen) return true;
		if (Row == Friends) TitleScreen->OpenFriends();
		else if (Row == Trophies) TitleScreen->OpenTrophies();
		else if (Row == Leaderboard) TitleScreen->OpenBoard();
		else if (Row == Name) TitleScreen->OpenName();
		else TitleScreen->OpenPicture();
		return true;
	case ESDMenuInput::Back:
		if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
