#include "SDControlsPage.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "SDControls.h"
#include "SDFiles.h"
#include "SDPadPicture.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	const TCHAR* kViews[] = {TEXT("Xbox"), TEXT("PlayStation"), TEXT("Switch"), TEXT("Keyboard"), TEXT("Guest keys")};
	constexpr int32 kViewCount = UE_ARRAY_COUNT(kViews);
	constexpr int32 kRows = int32(ESDAction::Count) + 1;
	constexpr double kRowsTop = 246.0;
	constexpr double kRowStep = 46.0;
	constexpr double kNameX = kMargin + kIndent;
	constexpr double kCapX = 500.0;         // the caps' middle
	constexpr double kCapWidth = 116.0;
	constexpr float kListenFor = 6.f;       // seconds
	constexpr double kPadWidth = 860.0;
	constexpr double kPadLeft = 860.0;
	constexpr double kPadTop = 230.0;
	const ESDPadButton kMarks[] = {ESDPadButton::South, ESDPadButton::East, ESDPadButton::West, ESDPadButton::North, ESDPadButton::LB, ESDPadButton::RB,
		ESDPadButton::LT, ESDPadButton::RT, ESDPadButton::LS, ESDPadButton::RS};
	const FLinearColor kInk(0.05f, 0.05f, 0.06f);
	const FLinearColor kLine(0.85f, 0.85f, 0.87f);
}

void USDControlsPage::BuildLayout(UCanvasPanel* Root)
{
	AddTabRow(Root, TArray<const TCHAR*>(kViews, kViewCount), ViewLabels, ViewLines);
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.5f), kTopLeft, FVector2D(330.0, kRowsTop + 275.0), FVector2D(540.0, 650.0));   // (its words read over the bright lamps too)
	for (int32 r = 0; r < kRows; ++r)
	{
		const double Y = kRowsTop + r * kRowStep;
		Names.Add(AddText(Root, TEXT(""), MenuFont(19, true), kWhite, kTopLeft, FVector2D(kNameX, Y), kLeft));
		Caps.Add(AddBox(Root, FLinearColor::White, kTopLeft, FVector2D(kCapX, Y), FVector2D(kCapWidth, 36.0)));
		CapTexts.Add(AddText(Root, TEXT(""), MenuFont(16, true), kLine, kTopLeft, FVector2D(kCapX, Y)));
	}
	for (int32 k = 0; k < kFirstKeys; ++k)
	{
		UTexture2D* Picture = FImageUtils::ImportFileAsTexture2D(FSDFiles::At(FSDPadPicture::Of(ESDPadKind(k)).File));
		PadTextures.Add(Picture);
		PadImages.Add(Picture ? AddImage(Root, Picture, kTopLeft, FVector2D(kPadLeft, kPadTop),
			FVector2D(kPadWidth, kPadWidth * FSDPadPicture::kHeight / FSDPadPicture::kWidth), kTopLeft) : nullptr);
	}
	for (const ESDPadButton B : kMarks)
	{
		const bool bRound = SDPadLook::IsFace(B) || B == ESDPadButton::LS || B == ESDPadButton::RS;
		MarkBacks.Add(AddBox(Root, FLinearColor::White, kTopLeft, FVector2D::ZeroVector, bRound ? FVector2D(52.0, 52.0) : FVector2D(66.0, 34.0)));
		MarkTexts.Add(AddText(Root, TEXT(""), SDPadLook::IsFace(B) ? BodyFont(20) : MenuFont(16, true), kLine, kTopLeft, FVector2D::ZeroVector));
	}
	Hint = AddText(Root, TEXT(""), MenuFont(17), kGrey, kTopLeft, FVector2D(kNameX, kRowsTop + kRows * kRowStep + 6.0), kLeft);
	Fixed = AddText(Root, TEXT(""), MenuFont(17), kGrey, kTopLeft, FVector2D(kPadLeft + kPadWidth / 2, kPadTop + 690.0));
	ShowView(0);
}

void USDControlsPage::OnOpened()
{
	Row = 0;
	StopListening();
}

void USDControlsPage::ShowView(int32 InView)
{
	View = (InView + kViewCount) % kViewCount;
	Row = FMath::Min(Row, ActionCount());
	Refresh();
}

int32 USDControlsPage::Held()
{
	const FSDControls& Controls = FSDControls::Get();
	return Controls.OnKeyboard(0) ? kFirstKeys : Controls.PadKind(0) == ESDPadKind::Other ? int32(ESDPadKind::Xbox) : int32(Controls.PadKind(0));
}

void USDControlsPage::StopListening()
{
	bListening = false;
	Refresh();
}

int32 USDControlsPage::FaceSize() const { return Kind() == ESDPadKind::PlayStation ? 30 : 18; }   // (its signs are drawn small in the font)

void USDControlsPage::Refresh()
{
	const FSDBindings& B = FSDBindings::Get();
	ShowChosenTab(ViewLabels, ViewLines, View);
	for (int32 r = 0; r < kRows; ++r)
	{
		const bool bAction = r < ActionCount();
		const bool bReset = r == ActionCount();
		const bool bChosen = r == Row;
		SetText(Names[r], bAction ? FString(FSDBindings::NameOf(ESDAction(r))) : bReset ? FString(TEXT("Reset to default")) : FString());
		SetTextColor(Names[r], bChosen ? kRed : kWhite);
		Caps[r]->SetVisibility(bAction ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		const bool bWaiting = bChosen && bListening;
		Caps[r]->SetBrush(FSlateRoundedBoxBrush(bWaiting ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.06f), 6.f, bChosen ? kRed : kLine, 1.5f));
		FString Text;
		FLinearColor Colour = kLine;
		if (bAction && IsPad())
		{
			Text = SDPadLook::NameOf(B.Pad(ESDAction(r)), Kind());
			Colour = SDPadLook::ColourOf(B.Pad(ESDAction(r)), Kind());
		}
		else if (bAction)
		{
			Text = SDPadLook::NameOf(B.Key(View - kFirstKeys, ESDAction(r)));
		}
		CapTexts[r]->SetFont(IsPad() && bAction && SDPadLook::IsFace(B.Pad(ESDAction(r))) ? BodyFont(FaceSize()) : MenuFont(16, true));
		SetText(CapTexts[r], bWaiting ? FString(TEXT("Press...")) : Text);
		SetTextColor(CapTexts[r], bWaiting ? kWhite : Colour);
	}
	for (int32 k = 0; k < PadImages.Num(); ++k)
	{
		if (PadImages[k]) PadImages[k]->SetVisibility(IsPad() && k == View ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	// the picture's buttons by their names, the chosen action's lit
	const ESDPadButton Lit = IsPad() && Row < ActionCount() ? B.Pad(ESDAction(Row)) : ESDPadButton::Count;
	for (int32 m = 0; m < MarkBacks.Num(); ++m)
	{
		const ESlateVisibility Seen = IsPad() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
		MarkBacks[m]->SetVisibility(Seen);
		MarkTexts[m]->SetVisibility(Seen);
		if (!IsPad()) continue;
		const bool bLit = kMarks[m] == Lit;
		const FVector2D At = FVector2D(kPadLeft, kPadTop) + FSDPadPicture::Of(Kind()).At(kMarks[m]) * (kPadWidth / FSDPadPicture::kWidth);
		CastChecked<UCanvasPanelSlot>(MarkBacks[m]->Slot)->SetPosition(At);
		CastChecked<UCanvasPanelSlot>(MarkTexts[m]->Slot)->SetPosition(At);
		MarkBacks[m]->SetBrush(FSlateRoundedBoxBrush(bLit ? kRed : kInk, SDPadLook::IsFace(kMarks[m]) || kMarks[m] == ESDPadButton::LS || kMarks[m] == ESDPadButton::RS ? 26.f : 8.f, kLine, 1.5f));
		if (SDPadLook::IsFace(kMarks[m])) MarkTexts[m]->SetFont(BodyFont(FaceSize() + 2));
		SetText(MarkTexts[m], SDPadLook::NameOf(kMarks[m], Kind()));
		SetTextColor(MarkTexts[m], bLit ? kWhite : SDPadLook::ColourOf(kMarks[m], Kind()));
	}
	SetText(Hint, bListening ? FString(IsPad() ? TEXT("Press the new button on the controller") : TEXT("Press the new key (Esc: leave it)"))
		: FString(TEXT("Confirm changes the button")));
	SetText(Fixed, IsPad() ? FString::Printf(TEXT("Move: left stick or D-pad      Dash: twice forward or back      Pause: %s"), *SDPadLook::NameOf(ESDPadButton::Menu, Kind()))
		: View == kFirstKeys ? FString(TEXT("Pause: Esc")) : FString(TEXT("For a guest on the same keyboard, when there is no controller")));
}

bool USDControlsPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (bListening)
	{
		return true;   // (the press is the new button: Update)
	}
	switch (Input)
	{
	case ESDMenuInput::Back: if (TitleScreen) TitleScreen->ShowMenu(); return true;
	case ESDMenuInput::Left:
	case ESDMenuInput::PrevTab: ShowView(View - 1); return true;
	case ESDMenuInput::Right:
	case ESDMenuInput::NextTab: ShowView(View + 1); return true;
	case ESDMenuInput::Up: Row = FMath::Max(Row - 1, 0); break;
	case ESDMenuInput::Down: Row = FMath::Min(Row + 1, ActionCount()); break;
	case ESDMenuInput::Confirm:
		if (Row == ActionCount())
		{
			if (IsPad()) FSDBindings::Get().ResetPad();
			else FSDBindings::Get().ResetKeys(View - kFirstKeys);
		}
		else
		{
			bListening = true;
			ListenFrom = GFrameCounter;
			ListenLeft = kListenFor;
		}
		break;
	default: return false;
	}
	Refresh();
	return true;
}

void USDControlsPage::Update(float DeltaTime, bool bOpen)
{
	if (!bListening || GFrameCounter <= ListenFrom)
	{
		return;
	}
	ListenLeft -= DeltaTime;
	const FSDControls& Controls = FSDControls::Get();
	if (!bOpen || ListenLeft <= 0.f || Controls.Start(0) || Controls.Start(1))
	{
		StopListening();
		return;
	}
	if (IsPad())
	{
		if (const TOptional<ESDPadButton> New = Controls.NewButton())
		{
			FSDBindings::Get().SetPad(ESDAction(Row), *New);
			StopListening();
		}
	}
	else if (const TOptional<FKey> New = Controls.NewKey())
	{
		FSDBindings::Get().SetKey(View - kFirstKeys, ESDAction(Row), *New);
		StopListening();
	}
}
