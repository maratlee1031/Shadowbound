#include "SDOnlinePage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"
#include "SDControls.h"
#include "SDGameInstance.h"
#include "SDOnline.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kLeftX = kMargin + kIndent;
	constexpr double kTop = 250.0;
	constexpr double kStep = 62.0;
	constexpr double kValueX = kLeftX + 300.0;
	constexpr double kCodeY = 470.0;
	constexpr double kBoxStep = 96.0;
}

void USDOnlinePage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.5f), FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));   // (the words stand out)
	for (int32 i = 0; i < kRows; ++i)
	{
		const double Y = kTop + i * kStep;
		Bars.Add(AddBox(Root, FLinearColor::Transparent, kTopLeft, FVector2D(kLeftX - 20.0, Y), FVector2D(4.0, 28.0), kLeft));
		Lines.Add(AddText(Root, TEXT(""), MenuFont(26, true), kWhite, kTopLeft, FVector2D(kLeftX, Y), kLeft));
		Values.Add(AddText(Root, TEXT(""), MenuFont(26, true, 40), kWhite, kTopLeft, FVector2D(kValueX, Y), kLeft));
	}
	Above = AddText(Root, TEXT(""), MenuFont(19, true, 120), kGrey, kTopLeft, FVector2D(kLeftX, kCodeY - 80.0), kLeft);
	for (int32 i = 0; i < sd::net::RoomCode::kLength; ++i)
	{
		const double X = kLeftX + 34.0 + i * kBoxStep;
		Letters.Add(AddText(Root, TEXT(""), MenuFont(64, true), kWhite, kTopLeft, FVector2D(X, kCodeY), FVector2D(0.5, 0.5)));
		Under.Add(AddBox(Root, FLinearColor::Transparent, kTopLeft, FVector2D(X, kCodeY + 52.0), FVector2D(68.0, 4.0), FVector2D(0.5, 0.5)));
	}
	Words = AddText(Root, TEXT(""), MenuFont(24, false, 20), kWhite, kTopLeft, FVector2D(kLeftX, kCodeY + 100.0), kTopLeft);
	Words->SetWrapTextAt(760.f);
}

void USDOnlinePage::OnOpened()
{
	const USDOnline* Online = USDOnline::Get(this);
	using E = USDOnline::EState;
	const E Now = Online ? Online->State() : E::Off;
	Go(Now == E::Off ? EPart::Choose : EPart::Looking);
}

void USDOnlinePage::Go(EPart InPart)
{
	Part = InPart;
	Row = 0;
	bCopied = false;
	if (Part == EPart::Typing)
	{
		Typed.Empty();
		Box = 0;
		bFresh = true;
	}
	Refresh();
}

void USDOnlinePage::Refresh()
{
	const USDOnline* Online = USDOnline::Get(this);
	if (!Online)
	{
		return;
	}
	TArray<TPair<FString, FString>> Rows;
	FString Code, Over, Say;
	switch (Part)
	{
	case EPart::Choose:
		Rows = {{TEXT("Create a room"), TEXT("")}, {TEXT("Join a room"), TEXT("")}};
		Say = TEXT("One player creates a room and tells the other its code. The other joins with that code.");
		break;
	case EPart::Typing:
		Over = TEXT("THE ROOM'S CODE");
		Code = Typed;
		Say = TEXT("Type it, or choose each letter with up and down.");
		break;
	case EPart::Looking:
		Over = Online->IsHost() ? TEXT("TELL THE OTHER PLAYER THIS CODE") : TEXT("ROOM");
		Code = Online->Code();
		Say = Online->Words();
		if (Online->IsHost() && Online->State() == USDOnline::EState::Looking)
		{
			Say += bCopied ? TEXT("\nCopied.") : TEXT("\nConfirm copies the code.");
		}
		break;
	}
	Row = Rows.Num() ? FMath::Clamp(Row, 0, Rows.Num() - 1) : 0;
	for (int32 i = 0; i < kRows; ++i)
	{
		const bool bThere = Rows.IsValidIndex(i);
		const bool bHere = bThere && i == Row;
		SetText(Lines[i], bThere ? Rows[i].Key : FString());
		SetText(Values[i], bThere && !Rows[i].Value.IsEmpty() ? (bHere ? FString::Printf(TEXT("<  %s  >"), *Rows[i].Value) : Rows[i].Value) : FString());
		SetTextColor(Lines[i], bHere ? kRed : kWhite);
		SetTextColor(Values[i], bHere ? kWhite : kGrey);
		Bars[i]->SetBrushColor(bHere ? kRed : FLinearColor::Transparent);
	}
	const bool bCode = Part == EPart::Typing || Part == EPart::Looking;
	for (int32 i = 0; i < Letters.Num(); ++i)
	{
		SetText(Letters[i], bCode && i < Code.Len() ? FString::Chr(Code[i]) : FString());
		Under[i]->SetBrushColor(!bCode ? FLinearColor::Transparent : Part == EPart::Typing && i == Box ? kRed : kGrey);
	}
	SetText(Above, Over);
	SetText(Words, RefusedFor > 0.f ? Refused : Say);
}

FString USDOnlinePage::KeyLetter()
{
	const TOptional<FKey> Key = FSDControls::Get().NewKey();
	const FString Name = Key ? Key->GetFName().ToString() : FString();
	static const TCHAR* Digits[] = {TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine")};
	for (int32 i = 0; i < 10; ++i)
	{
		if (Name == Digits[i] || Name == FString(TEXT("NumPad")) + Digits[i])
		{
			return FString::FromInt(i);
		}
	}
	return Name.Len() == 1 && FChar::IsAlpha(Name[0]) ? Name.ToUpper() : FString();
}

void USDOnlinePage::Type(const FString& Letter)
{
	// (Ctrl+V: a code sent by message)
	if (Letter == TEXT("V") && FSlateApplication::Get().GetModifierKeys().IsControlDown())
	{
		FString Copied;
		FPlatformApplicationMisc::ClipboardPaste(Copied);
		const std::string Tidy = sd::net::RoomCode::tidy(TCHAR_TO_UTF8(*Copied.TrimStartAndEnd()));
		if (!Tidy.empty())
		{
			Typed = UTF8_TO_TCHAR(Tidy.c_str());
			Box = sd::net::RoomCode::kLength - 1;
		}
	}
	else if (sd::net::RoomCode::alphabet().find(char(Letter[0])) != std::string::npos)
	{
		Typed = Typed.Left(Box) + Letter + Typed.Mid(Box + 1);
		Box = FMath::Min(Box + 1, sd::net::RoomCode::kLength - 1);
	}
	else
	{
		Refused = TEXT("Codes have no 0, 1, I, L or O.");
		RefusedFor = 1.6f;
	}
}

void USDOnlinePage::Update(float DeltaTime, bool bOpen)
{
	const USDOnline* Online = USDOnline::Get(this);
	if (!bOpen || !Online)
	{
		return;
	}
	RefusedFor = FMath::Max(0.f, RefusedFor - DeltaTime);
	using E = USDOnline::EState;
	const E Now = Online->State();
	if (Part == EPart::Typing)
	{
		const FString Letter = bFresh ? FString() : KeyLetter();
		bFresh = false;
		if (!Letter.IsEmpty())
		{
			Type(Letter);
		}
	}
	// somebody is there: both go and choose (ASDSelectGameMode)
	if (USDGameInstance* GI = USDGameInstance::Get(this); GI && Part == EPart::Looking && Now == E::Room && !bGoing)
	{
		bGoing = true;
		GI->OpenScreen(ESDScreen::Select);
		return;
	}
	Refresh();
}

bool USDOnlinePage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	USDOnline* Online = USDOnline::Get(this);
	if (!Online || (Player != 0 && Part != EPart::Choose))
	{
		return false;
	}
	const std::string& All = sd::net::RoomCode::alphabet();
	// a letter on the keyboard is a letter here, whatever else it does in menus
	if (Part == EPart::Typing && !KeyLetter().IsEmpty())
	{
		return true;   // (Update types it)
	}
	switch (Input)
	{
	case ESDMenuInput::Up:
	case ESDMenuInput::Down:
	{
		const int32 By = Input == ESDMenuInput::Up ? -1 : 1;
		if (Part == EPart::Typing)
		{
			const int32 N = int32(All.size());
			const int32 At = Box < Typed.Len() ? int32(All.find(char(Typed[Box]))) : (By > 0 ? -1 : 0);
			Typed = Typed.Left(Box) + FString::Chr(TCHAR(All[size_t((At + By + N) % N)])) + Typed.Mid(Box + 1);
		}
		else if (Part != EPart::Looking)
		{
			Row = (Row + By + 2) % 2;
		}
		break;
	}
	case ESDMenuInput::Left:
	case ESDMenuInput::Right:
	{
		const int32 By = Input == ESDMenuInput::Left ? -1 : 1;
		if (Part == EPart::Typing)
		{
			Box = FMath::Clamp(Box + By, 0, FMath::Min(Typed.Len(), sd::net::RoomCode::kLength - 1));
		}
		break;
	}
	case ESDMenuInput::Confirm:
		if (Part == EPart::Choose)
		{
			if (Row == 0)
			{
				Online->CreateRoom();
				Go(EPart::Looking);
			}
			else
			{
				Go(EPart::Typing);
			}
		}
		else if (Part == EPart::Typing)
		{
			if (Typed.Len() < sd::net::RoomCode::kLength && Box < Typed.Len())
			{
				Box = Typed.Len();   // (a pad: on to the next letter)
			}
			else if (Online->JoinRoom(Typed))
			{
				Go(EPart::Looking);
			}
			else
			{
				Refused = TEXT("A code has six letters or digits.");
				RefusedFor = 1.6f;
			}
		}
		else if (Part == EPart::Looking && Online->IsHost() && Online->State() == USDOnline::EState::Looking)
		{
			FPlatformApplicationMisc::ClipboardCopy(*Online->Code());
			bCopied = true;
		}
		break;
	case ESDMenuInput::Back:
		if (const TOptional<FKey> Key = FSDControls::Get().NewKey(); Part == EPart::Typing && Key && *Key == EKeys::BackSpace && !Typed.IsEmpty())
		{
			Typed.LeftChopInline(1);
			Box = FMath::Min(Box, Typed.Len());
			return true;
		}
		if (Part == EPart::Choose)
		{
			if (TitleScreen) TitleScreen->ShowMenu();
			return true;
		}
		Online->Leave();
		Go(EPart::Choose);
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
