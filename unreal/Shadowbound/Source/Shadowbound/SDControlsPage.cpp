#include "SDControlsPage.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	// the controller: the pad (data/ui/pad.png, made by tools/make_pad_diagram.py) in the middle, the
	// shoulder buttons' uses beside it and four columns under it. A button is named as the game draws its
	// picture (AddButton): A B X Y, LB RB LT RT, LS, View, Menu, Up Down Left Right (the d-pad); "LT+RT" is
	// two buttons pressed together.
	struct FPadRow { const TCHAR* Button; const TCHAR* Text; };
	const FPadRow kPadLeft[] = {{TEXT("LT"), TEXT("Fatal Blow (with RT)")}, {TEXT("LB"), TEXT("Throw")}, {TEXT("View"), TEXT("Training: low health")}};
	const FPadRow kPadRight[] = {{TEXT("RT"), TEXT("Block")}, {TEXT("RB"), TEXT("Block")}, {TEXT("Menu"), TEXT("Pause")}};
	struct FPadColumn { const TCHAR* Title; TArray<FPadRow> Rows; };
	const FPadColumn kPadColumns[] = {
		{TEXT("Left stick"), {{TEXT("LS"), TEXT("Move, as the D-pad")}}},
		{TEXT("D-pad"), {{TEXT("Up"), TEXT("Jump")}, {TEXT("Down"), TEXT("Crouch")}, {TEXT("Left"), TEXT("Walk left")}, {TEXT("Right"), TEXT("Walk right")}}},
		{TEXT("Face buttons"), {{TEXT("Y"), TEXT("Back punch")}, {TEXT("X"), TEXT("Front punch")}, {TEXT("B"), TEXT("Back kick")}, {TEXT("A"), TEXT("Front kick")}}},
		{TEXT("Together"), {{TEXT("LT+RT"), TEXT("Fatal Blow")}, {TEXT("LB"), TEXT("Hold back: back throw")}, {TEXT("LB"), TEXT("When grabbed: break free")}, {TEXT("RT"), TEXT("In a special: stronger")}, {TEXT("Right+Right"), TEXT("Dash")}}},
	};
	constexpr double kPadWidth = 620.0;    // on screen; the picture is 1570 x 1180
	constexpr double kPadHeight = kPadWidth * 1180.0 / 1570.0;
	constexpr double kPadTop = 200.0;
	const TCHAR* kViews[] = {TEXT("Controller"), TEXT("Keyboard")};
	constexpr int32 kViewCount = UE_ARRAY_COUNT(kViews);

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
}

void USDControlsPage::BuildLayout(UCanvasPanel* Root)
{
	AddTabRow(Root, TArray<const TCHAR*>(kViews, kViewCount), ViewLabels, ViewLines);
	BuildController(Root);
	BuildKeyboard(Root);
	ShowView(0);
}

void USDControlsPage::BuildController(UCanvasPanel* Root)
{
	// the pad in the middle
	const double PadLeft = 960.0 - kPadWidth / 2;
	PadPicture = FImageUtils::ImportFileAsTexture2D(FString(UTF8_TO_TCHAR(SD_REPO_DIR)) / TEXT("data/ui/pad.png"));
	if (PadPicture)
	{
		PadParts.Add(AddImage(Root, PadPicture, kTopLeft, FVector2D(PadLeft, kPadTop), FVector2D(kPadWidth, kPadHeight), kTopLeft));
	}
	// the shoulder buttons and view / menu beside it: on the left, the use and then the button (next to the
	// pad); on the right, the button and then the use
	constexpr double Gap = 34.0;     // between the pad and the buttons' pictures
	constexpr double RowStep = 52.0;
	for (int32 r = 0; r < UE_ARRAY_COUNT(kPadLeft); ++r)
	{
		const double Y = kPadTop + 22.0 + r * RowStep;
		const double ButtonLeft = PadLeft - Gap - 42.0;
		AddButton(Root, PadParts, kPadLeft[r].Button, FVector2D(ButtonLeft, Y));
		PadParts.Add(AddText(Root, kPadLeft[r].Text, MenuFont(18), kWhite, kTopLeft, FVector2D(ButtonLeft - 16.0, Y), FVector2D(1.0, 0.5)));
		const double RightLeft = PadLeft + kPadWidth + Gap;
		const double W = AddButton(Root, PadParts, kPadRight[r].Button, FVector2D(RightLeft, Y));
		PadParts.Add(AddText(Root, kPadRight[r].Text, MenuFont(18), kWhite, kTopLeft, FVector2D(RightLeft + W + 16.0, Y), kLeft));
	}
	// four columns under it: a heading with its button, a line, a row per use
	constexpr double ColumnWidth = 360.0;
	constexpr double ColumnsTop = kPadTop + kPadHeight + 60.0;
	const double ColumnsLeft = 960.0 - ColumnWidth * UE_ARRAY_COUNT(kPadColumns) / 2 + 20.0;
	for (int32 c = 0; c < UE_ARRAY_COUNT(kPadColumns); ++c)
	{
		const FPadColumn& Column = kPadColumns[c];
		const double X = ColumnsLeft + c * ColumnWidth;
		PadParts.Add(AddText(Root, Column.Title, MenuFont(17, true, 40), kGrey, kTopLeft, FVector2D(X, ColumnsTop), kLeft));
		PadParts.Add(AddBox(Root, FLinearColor(1.f, 1.f, 1.f, 0.25f), kTopLeft, FVector2D(X, ColumnsTop + 22.0), FVector2D(ColumnWidth - 50.0, 1.0), kLeft));
		for (int32 r = 0; r < Column.Rows.Num(); ++r)
		{
			const double Y = ColumnsTop + 58.0 + r * 44.0;
			const double W = AddButton(Root, PadParts, Column.Rows[r].Button, FVector2D(X, Y));
			PadParts.Add(AddText(Root, Column.Rows[r].Text, MenuFont(17), kWhite, kTopLeft, FVector2D(X + W + 14.0, Y), kLeft));
		}
	}
}

void USDControlsPage::BuildKeyboard(UCanvasPanel* Root)
{
	// two tables side by side, each key on a cap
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

double USDControlsPage::AddButton(UCanvasPanel* Root, TArray<TObjectPtr<UWidget>>& Into, const FString& Button, const FVector2D& At)
{
	// a pad button's picture, its left edge at At (centred up and down); returns how wide it is.
	// "LT+RT": the two side by side with a plus between.
	const FLinearColor Line(0.85f, 0.85f, 0.87f);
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

void USDControlsPage::ShowView(int32 InView)
{
	View = (InView + kViewCount) % kViewCount;
	ShowChosenTab(ViewLabels, ViewLines, View);
	for (UWidget* W : PadParts)
	{
		W->SetVisibility(View == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	for (UWidget* W : KeyParts)
	{
		W->SetVisibility(View == 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

bool USDControlsPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	// left / right (or LB / RB): Controller and Keyboard; back or confirm: the menu
	switch (Input)
	{
	case ESDMenuInput::Back:
	case ESDMenuInput::Confirm: if (TitleScreen) TitleScreen->ShowMenu(); return true;
	case ESDMenuInput::Left:
	case ESDMenuInput::PrevTab: ShowView(View - 1); return true;
	case ESDMenuInput::Right:
	case ESDMenuInput::NextTab: ShowView(View + 1); return true;
	default: return false;
	}
}
