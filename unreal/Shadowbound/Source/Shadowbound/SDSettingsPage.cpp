#include "SDSettingsPage.h"

#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "SDSettings.h"
#include "SDSounds.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	using ERow = FSDSettings::ERow;
	constexpr int32 kRows = int32(ERow::Count);
	constexpr double kTop = 210.0;
	constexpr double kStep = 52.0;
	constexpr double kValueX = 700.0;

	// what a row is for
	const TCHAR* kHelp[] = {TEXT("Lower it if the picture is not smooth, or the computer gets hot and loud"),
		TEXT("Borderless always uses the desktop's own"), TEXT("Borderless is the easiest to switch out of"),
		TEXT("The fight itself runs 60 times a second. A higher limit makes the graphics card work much harder"),
		TEXT("No torn pictures, but the controls answer a little later"), TEXT("Xbox controllers shake with the blows"),
		TEXT("The music of the menus and the fights"), TEXT("The blows, the voices and the menus"),
		TEXT("Picks the quality for this computer again")};
}

void USDSettingsPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.5f), kTopLeft, FVector2D(530.0, 455.0), FVector2D(940.0, 620.0));   // (its words read over the bright lamps too)
	for (int32 r = 0; r <= kRows; ++r)
	{
		const double Y = kTop + r * kStep + (r == kRows ? 20.0 : 0.0);
		Names.Add(AddText(Root, r < kRows ? FSDSettings::NameOf(ERow(r)) : TEXT("Reset to default"), MenuFont(21, true), kWhite, kTopLeft, FVector2D(kMargin + kIndent, Y), kLeft));
		Values.Add(AddText(Root, TEXT(""), MenuFont(21, true), kWhite, kTopLeft, FVector2D(kValueX, Y)));
	}
	Help = AddText(Root, TEXT(""), MenuFont(18), kGrey, kTopLeft, FVector2D(kMargin + kIndent, kTop + (kRows + 1) * kStep + 40.0), kLeft);
}

void USDSettingsPage::Refresh()
{
	for (int32 r = 0; r <= kRows; ++r)
	{
		const FString Value = r < kRows ? FSDSettings::Get().ValueOf(ERow(r)) : FString();
		SetTextColor(Names[r], r == Row ? kRed : kWhite);
		SetText(Values[r], r == Row && r < kRows ? FString::Printf(TEXT("<   %s   >"), *Value) : Value);
	}
	SetText(Help, kHelp[Row]);
	if (USDSounds* Sounds = USDSounds::Get(this))
	{
		Sounds->Loudness();   // (heard at once)
	}
}

bool USDSettingsPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Up: Row = FMath::Max(Row - 1, 0); break;
	case ESDMenuInput::Down: Row = FMath::Min(Row + 1, kRows); break;
	case ESDMenuInput::Left:
	case ESDMenuInput::Right:
		if (Row < kRows) FSDSettings::Get().Change(ERow(Row), Input == ESDMenuInput::Left ? -1 : 1);
		if (Row == int32(ERow::Sound)) USDSounds::Sample(this, TEXT("hit_heavy"));   // (a blow, as loud as it will be)
		break;
	case ESDMenuInput::Confirm:
		if (Row < kRows) FSDSettings::Get().Change(ERow(Row), 1);
		else FSDSettings::Get().ResetToDefault();
		break;
	case ESDMenuInput::Back:
		if (Leave)
		{
			const TFunction<void()> Go = Leave;   // (this page is gone after it)
			Go();
		}
		else if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
