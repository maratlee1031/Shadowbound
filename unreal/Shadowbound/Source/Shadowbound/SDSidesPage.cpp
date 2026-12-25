#include "SDSidesPage.h"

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
#include "SDSettings.h"
#include "SDTitleGameMode.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	const FVector2D kTop(0.5, 0.0);          // everything hangs from the middle of the top edge
	constexpr double kSideX = 540.0;         // the sides' middles, left and right of it
	constexpr double kSideWidth = 460.0;
	constexpr double kSideTop = 210.0;
	constexpr double kSideBottom = 900.0;
	constexpr double kRowsTop = 310.0;
	constexpr double kRowMost = 190.0;       // the most one row takes
	constexpr double kPictureWidth = 176.0;
	constexpr float kSlide = 14.f;           // how fast a picture slides over (1/s)
}

void USDSidesPage::BuildLayout(UCanvasPanel* Root)
{
	// (the middle, for those nobody has: a fainter ground)
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.42f), kTop, FVector2D(0.0, (kSideTop + kSideBottom) / 2), FVector2D(2.0 * kSideX - kSideWidth, kSideBottom - kSideTop));
	for (int32 s = 0; s < 2; ++s)
	{
		const double X = s == 0 ? -kSideX : kSideX;
		AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.68f), kTop, FVector2D(X, (kSideTop + kSideBottom) / 2), FVector2D(kSideWidth, kSideBottom - kSideTop));
		SideLines.Add(AddBox(Root, kRed, kTop, FVector2D(X, kSideTop), FVector2D(kSideWidth, 3.0)));
		SideNames.Add(AddText(Root, TEXT(""), MenuFont(28, true, 60), kWhite, kTop, FVector2D(X, kSideTop + 46.0)));
	}
	for (int32 k = 0; k <= int32(ESDPadKind::Other); ++k)
	{
		PadPictures.Add(FImageUtils::ImportFileAsTexture2D(FSDFiles::At(FSDPadPicture::Of(ESDPadKind(k)).File)));
	}
	const FVector2D Size(kPictureWidth, kPictureWidth * FSDPadPicture::kHeight / FSDPadPicture::kWidth);
	for (int32 r = 0; r < kRows; ++r)
	{
		Pictures.Add(AddImage(Root, PadPictures[0].Get(), kTop, FVector2D::ZeroVector, Size));
		KeyGlyphs.Add(AddText(Root, TEXT("\xE765"), IconFont(76), kWhite, kTop, FVector2D::ZeroVector));   // a keyboard
		Names.Add(AddText(Root, TEXT(""), MenuFont(16, true, 40), kWhite, kTop, FVector2D::ZeroVector));
		ArrowsLeft.Add(AddText(Root, TEXT("\xE76B"), IconFont(22), kGrey, kTop, FVector2D::ZeroVector));
		ArrowsRight.Add(AddText(Root, TEXT("\xE76C"), IconFont(22), kGrey, kTop, FVector2D::ZeroVector));
	}
	Line = AddText(Root, TEXT(""), MenuFont(21), kWhite, kTop, FVector2D(0.0, 950.0));
}

void USDSidesPage::OnOpened()
{
	FSDControls::Get().BeginSides();
	Shown = -1;
	Refused = 0.f;
	Refresh();
}

bool USDSidesPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	FSDControls& C = FSDControls::Get();
	switch (Input)
	{
	case ESDMenuInput::Confirm:
		if (!C.SideTaken(0) || !C.SideTaken(1))
		{
			Refused = 1.f;
			return true;
		}
		C.KeepSides();
		if (Mode()) Mode()->StartSelect(false);
		return true;
	case ESDMenuInput::Back:
		if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return true;   // (left and right: Update asks which pad it was)
	}
}

void USDSidesPage::Update(float DeltaTime, bool bOpen)
{
	if (!bOpen) return;
	FSDControls& C = FSDControls::Get();
	const int32 Count = FMath::Min(C.DeviceCount(), kRows);
	for (int32 d = 0; d < Count; ++d)
	{
		if (const int32 Push = C.PushOf(d))
		{
			C.MoveSide(d, Push);
			Lit[d] = 1.f;
		}
		Lit[d] = FMath::Max(0.f, Lit[d] - DeltaTime * 2.5f);
		const int32 Side = C.SideOf(d);
		At[d] = FMath::FInterpTo(At[d], Side == 0 ? -1.f : Side == 1 ? 1.f : 0.f, DeltaTime, kSlide);
	}
	Refused = FMath::Max(0.f, Refused - DeltaTime * 1.2f);
	Refresh();
}

void USDSidesPage::PlaceRow(int32 Row, double X, double Y)
{
	auto Put = [](UWidget* W, double PX, double PY) { if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(W->Slot)) S->SetPosition(FVector2D(PX, PY)); };
	Put(Pictures[Row], X, Y);
	Put(KeyGlyphs[Row], X, Y);
	Put(Names[Row], X, Y + 82.0);
	Put(ArrowsLeft[Row], X - 132.0, Y);
	Put(ArrowsRight[Row], X + 132.0, Y);
}

void USDSidesPage::Refresh()
{
	const FSDControls& C = FSDControls::Get();
	const int32 Count = FMath::Min(C.DeviceCount(), kRows);
	if (Count != Shown)
	{
		// (opened, or one came or went: they are where they belong at once)
		Shown = Count;
		for (int32 d = 0; d < Count; ++d) At[d] = C.SideOf(d) == 0 ? -1.f : C.SideOf(d) == 1 ? 1.f : 0.f;
	}
	auto Show = [](UWidget* W, bool bIt) { W->SetVisibility(bIt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); };
	const double Pitch = FMath::Min(kRowMost, (kSideBottom - kRowsTop) / FMath::Max(Count, 1));
	const float Scale = FMath::Min(1.f, float(Pitch / kRowMost) * 1.05f);
	for (int32 r = 0; r < kRows; ++r)
	{
		const bool bRow = r < Count;
		const bool bKeys = bRow && C.IsKeys(r);
		const int32 Side = bRow ? C.SideOf(r) : -1;
		Show(Pictures[r], bRow && !bKeys);
		Show(KeyGlyphs[r], bKeys);
		Show(Names[r], bRow);
		Show(ArrowsLeft[r], bRow && Side != 0);
		Show(ArrowsRight[r], bRow && Side != 1);
		if (!bRow) continue;
		if (!bKeys) Pictures[r]->SetBrushResourceObject(PadPictures[int32(C.DeviceKind(r))].Get());
		SetText(Names[r], C.DeviceName(r));
		PlaceRow(r, At[r] * kSideX, kRowsTop + Pitch * (r + 0.5) - 20.0);
		// (nobody's: fainter)
		const float Alpha = Side < 0 ? 0.75f : 1.f;
		const FLinearColor Tint = FMath::Lerp(kWhite, kRed, Lit[r]);
		Pictures[r]->SetColorAndOpacity(FLinearColor(Tint.R, Tint.G, Tint.B, Alpha));
		Pictures[r]->SetRenderScale(FVector2D(Scale));
		KeyGlyphs[r]->SetRenderScale(FVector2D(Scale));
		SetTextColor(KeyGlyphs[r], FLinearColor(Tint.R, Tint.G, Tint.B, Alpha));
		SetTextColor(Names[r], Side < 0 ? FLinearColor(0.75f, 0.75f, 0.77f) : kWhite);
	}
	bool bBoth = true;
	for (int32 s = 0; s < 2; ++s)
	{
		const bool bTaken = C.SideTaken(s);
		bBoth &= bTaken;
		SetText(SideNames[s], FSDSettings::Get().Called(s));
		SetTextColor(SideNames[s], bTaken ? kWhite : kGrey);
		SideLines[s]->SetBrushColor(bTaken ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.25f));
	}
	SetText(Line, bBoth ? TEXT("Push left or right on your own controller to change sides") : TEXT("Each side needs a controller or the keyboard"));
	SetTextColor(Line, bBoth ? kGrey : FMath::Lerp(kWhite, kRed, Refused));
}
