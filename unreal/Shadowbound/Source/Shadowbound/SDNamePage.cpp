#include "SDNamePage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "SDControls.h"
#include "SDCoreIncludes.h"
#include "SDSettings.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kLeftX = kMargin + kIndent;
	constexpr double kTop = 300.0;
	constexpr double kValueX = kLeftX + 230.0;
	constexpr double kBoxStep = 54.0;
	constexpr int32 kLongest = int32(sd::net::kNameLength);
	// up and down go through these
	const FString kAll = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_. ");
}

void USDNamePage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.5f), kTopLeft, FVector2D(620.0, 340.0), FVector2D(1120.0, 300.0));
	AddText(Root, TEXT("Your name"), MenuFont(24, true), kRed, kTopLeft, FVector2D(kLeftX, kTop), kLeft);
	for (int32 i = 0; i < kLongest; ++i)
	{
		const double X = kValueX + 20.0 + i * kBoxStep;
		Letters.Add(AddText(Root, TEXT(""), MenuFont(34, true), kWhite, kTopLeft, FVector2D(X, kTop)));
		Under.Add(AddBox(Root, kGrey, kTopLeft, FVector2D(X, kTop + 34.0), FVector2D(kBoxStep - 12.0, 3.0)));
	}
	AddHint(AddText(Root, TEXT(""), MenuFont(20), kGrey, kTopLeft, FVector2D(kLeftX, kTop + 110.0), kLeft),
		TEXT("Type it, or choose each letter with up and down.     {A}  Done     {B}  Cancel"));
}

void USDNamePage::OnOpened()
{
	bFresh = true;
	Typed = FSDSettings::Get().PlayerName().ToUpper();
	Box = Typed.Len();
	Time = 0.f;
	Refresh();
}

TCHAR USDNamePage::KeyWrites()
{
	const TOptional<FKey> Key = FSDControls::Get().NewKey();
	if (!Key || Key->IsGamepadKey())
	{
		return 0;
	}
	const FString Name = Key->GetFName().ToString();
	static const TCHAR* Digits[] = {TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine")};
	const bool bShift = FSlateApplication::Get().GetModifierKeys().IsShiftDown();
	for (int32 i = 0; i < 10; ++i)
	{
		if (Name == Digits[i] || Name == FString(TEXT("NumPad")) + Digits[i])
		{
			return TCHAR('0' + i);
		}
	}
	if (*Key == EKeys::SpaceBar) return ' ';
	if (*Key == EKeys::Hyphen) return bShift ? '_' : '-';
	if (*Key == EKeys::Subtract) return '-';
	if (*Key == EKeys::Underscore) return '_';
	if (*Key == EKeys::Period || *Key == EKeys::Decimal) return '.';
	return Name.Len() == 1 && FChar::IsAlpha(Name[0]) ? FChar::ToUpper(Name[0]) : 0;   // (the game writes names in capitals)
}

void USDNamePage::Finish(bool bKeep)
{
	if (bKeep)
	{
		FSDSettings::Get().SetPlayerName(Typed);
	}
	if (TitleScreen) TitleScreen->OpenProfile();
}

void USDNamePage::Refresh()
{
	for (int32 i = 0; i < Letters.Num(); ++i)
	{
		SetText(Letters[i], i < Typed.Len() ? FString::Chr(Typed[i]) : FString());
		const bool bCursor = i == FMath::Min(Box, kLongest - 1);
		Under[i]->SetBrushColor(bCursor ? (FMath::Fmod(Time, 0.9f) < 0.6f ? kRed : kGrey) : FLinearColor(1.f, 1.f, 1.f, 0.2f));
	}
}

void USDNamePage::Update(float DeltaTime, bool bOpen)
{
	if (!bOpen)
	{
		return;
	}
	Time += DeltaTime;
	const TCHAR Letter = bFresh ? 0 : KeyWrites();
	bFresh = false;
	if (Letter && Box < kLongest)
	{
		Typed = Typed.Left(Box) + FString::Chr(Letter) + Typed.Mid(Box + 1);
		++Box;
	}
	Refresh();
}

bool USDNamePage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	// a letter on the keyboard is a letter here, whatever else it does in menus
	if (KeyWrites())
	{
		return true;   // (Update writes it)
	}
	const bool bUp = Input == ESDMenuInput::Up;
	switch (Input)
	{
	case ESDMenuInput::Up:
	case ESDMenuInput::Down:
		if (Box < kLongest)
		{
			const int32 N = kAll.Len();
			int32 At = INDEX_NONE;
			if (Box < Typed.Len())
			{
				kAll.FindChar(FChar::ToUpper(Typed[Box]), At);
			}
			At = At == INDEX_NONE ? 0 : (At + (bUp ? N - 1 : 1)) % N;
			Typed = Typed.Left(Box) + FString::Chr(kAll[At]) + Typed.Mid(Box + 1);
		}
		break;
	case ESDMenuInput::Left:
	case ESDMenuInput::Right:
		Box = FMath::Clamp(Box + (Input == ESDMenuInput::Left ? -1 : 1), 0, FMath::Min(Typed.Len(), kLongest - 1));
		break;
	case ESDMenuInput::Confirm:
		Finish(true);
		return true;
	case ESDMenuInput::Back:
		if (const TOptional<FKey> Key = FSDControls::Get().NewKey(); Key && *Key == EKeys::BackSpace)
		{
			// (the letter before the cursor)
			if (Box > 0)
			{
				Typed = Typed.Left(Box - 1) + Typed.Mid(Box);
				--Box;
			}
			break;
		}
		Finish(false);
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
