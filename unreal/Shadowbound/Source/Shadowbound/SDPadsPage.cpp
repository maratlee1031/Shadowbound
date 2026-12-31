#include "SDPadsPage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "SDBlueRadio.h"
#include "SDControls.h"
#include "SDFiles.h"
#include "SDPadPicture.h"
#include "SDPhonePads.h"
#include "SDCoreIncludes.h"
#include "SDSwitch2Pads.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;
using sd::blue::Radio;

namespace
{
	constexpr double kLeftX = kMargin + kIndent;
	constexpr double kTop = 214.0;
	constexpr double kListTop = 262.0;
	constexpr double kPadStep = 104.0;
	constexpr double kPadWidth = 700.0;
	constexpr double kPicture = 104.0;
	constexpr double kRightX = 1010.0;
	constexpr double kRightWidth = 780.0;
	constexpr double kHelpTop = 330.0;
	constexpr double kEntriesTop = 640.0;
	constexpr double kEntryStep = 58.0;
	constexpr double kPhoneTop = 716.0;
	constexpr double kCode = 210.0;
	constexpr double kValueX = kRightX + 390.0;

	const TCHAR* StatusOf(sd::blue::State S)
	{
		switch (S)
		{
		case sd::blue::State::Searching: return TEXT("Searching");
		case sd::blue::State::Connecting: return TEXT("Connecting");
		case sd::blue::State::NoBluetooth: return TEXT("Bluetooth is off. Turn it on in Windows.");
		case sd::blue::State::Failed: return TEXT("Bluetooth does not answer.");
		default: return TEXT("Starting");
		}
	}
}

void USDPadsPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.5f), FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));   // (the words stand out)
	AddText(Root, TEXT("CONNECTED"), MenuFont(18, true, 200), kGrey, kTopLeft, FVector2D(kLeftX, kTop), kLeft);
	for (int32 k = 0; k <= int32(ESDPadKind::Other); ++k)
	{
		PadPictures.Add(FImageUtils::ImportFileAsTexture2D(FSDFiles::At(FString(FSDPadPicture::Of(ESDPadKind(k)).File).Replace(TEXT(".png"), TEXT("_small.png")))));
	}
	const FVector2D Size(kPicture, kPicture * FSDPadPicture::kHeight / FSDPadPicture::kWidth);
	for (int32 i = 0; i < kPads; ++i)
	{
		const double Y = kListTop + (i + 0.5) * kPadStep;
		Backs.Add(AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.55f), kTopLeft, FVector2D(kLeftX, Y), FVector2D(kPadWidth, kPadStep - 10.0), kLeft));
		Pictures.Add(AddImage(Root, PadPictures[0].Get(), kTopLeft, FVector2D(kLeftX + 80.0, Y), Size));
		Names.Add(AddText(Root, TEXT(""), MenuFont(23, true), kWhite, kTopLeft, FVector2D(kLeftX + 170.0, Y - 15.0), kLeft));
		Ways.Add(AddText(Root, TEXT(""), MenuFont(17), kGrey, kTopLeft, FVector2D(kLeftX + 170.0, Y + 19.0), kLeft));
	}
	None = AddText(Root, TEXT("No controller yet. Plug one in, connect it by Bluetooth, or use a phone."), MenuFont(21), kWhite, kTopLeft, FVector2D(kLeftX, kListTop + 40.0), kLeft);

	AddText(Root, TEXT("PHONE"), MenuFont(18, true, 200), kGrey, kTopLeft, FVector2D(kLeftX, kPhoneTop), kLeft);
	Code = AddImage(Root, nullptr, kTopLeft, FVector2D(kLeftX + kCode / 2.0, kPhoneTop + 28.0 + kCode / 2.0), FVector2D(kCode, kCode));
	AddText(Root, TEXT("Your phone as a controller"), MenuFont(20, true), kWhite, kTopLeft, FVector2D(kLeftX + kCode + 32.0, kPhoneTop + 50.0), kLeft);
	PhoneWords = AddText(Root, TEXT(""), MenuFont(18), FLinearColor(0.75f, 0.75f, 0.77f), kTopLeft, FVector2D(kLeftX + kCode + 32.0, kPhoneTop + 74.0), kTopLeft);
	PhoneWords->SetWrapTextAt(float(kPadWidth - kCode - 32.0));

	AddText(Root, TEXT("BLUETOOTH"), MenuFont(18, true, 200), kGrey, kTopLeft, FVector2D(kRightX, kTop), kLeft);
	Status = AddText(Root, TEXT(""), MenuFont(26, true), kWhite, kTopLeft, FVector2D(kRightX, kTop + 52.0), kLeft);
	const TCHAR* const Help[][2] = {
		{TEXT("Joy-Con 2, Switch 2 Pro Controller"), TEXT("Hold the small round SYNC button until the lights run. It connects by itself. Joy-Con 2 need both: first one, then the other.")},
		{TEXT("Xbox, PlayStation, Switch and others"), TEXT("Hold the pairing button until the light blinks. The controller appears below: choose it to connect.")}};
	for (int32 i = 0; i < 2; ++i)
	{
		const double Y = kHelpTop + i * 138.0;
		AddText(Root, Help[i][0], MenuFont(20, true), kWhite, kTopLeft, FVector2D(kRightX, Y), kLeft);
		UTextBlock* Words = AddText(Root, Help[i][1], MenuFont(18), FLinearColor(0.75f, 0.75f, 0.77f), kTopLeft, FVector2D(kRightX, Y + 22.0), kTopLeft);
		Words->SetWrapTextAt(float(kRightWidth));
	}
	for (int32 i = 0; i < kEntries; ++i)
	{
		const double Y = kEntriesTop + i * kEntryStep;
		Bars.Add(AddBox(Root, FLinearColor::Transparent, kTopLeft, FVector2D(kRightX - 20.0, Y), FVector2D(4.0, 28.0), kLeft));
		Lines.Add(AddText(Root, TEXT(""), MenuFont(23, true), kWhite, kTopLeft, FVector2D(kRightX, Y), kLeft));
		Values.Add(AddText(Root, TEXT(""), MenuFont(23, true, 20), kWhite, kTopLeft, FVector2D(kValueX, Y), kLeft));
	}
}

void USDPadsPage::NativeDestruct()
{
	if (bWasOpen) Radio::get().search(false);
	bWasOpen = false;
	Super::NativeDestruct();
}

void USDPadsPage::OnOpened()
{
	Chosen = 0;
	ShowPhone();
	Refresh();
}

void USDPadsPage::ShowPhone()
{
	FSDPhonePads& Phones = FSDPhonePads::Get();
	const bool bOpen = Phones.Open();
	Code->SetVisibility(bOpen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	SetText(PhoneWords, bOpen ? FString::Printf(TEXT("Same Wi-Fi as this computer. Point the phone's camera at the code and open the page. Two phones can play at once.\n\n%s"), *Phones.Address())
		: FString(TEXT("This computer is on no network.")));
	if (!bOpen || PhoneAt == Phones.Address()) return;
	PhoneAt = Phones.Address();
	// dark on light, with the light edge a phone's camera needs; big enough not to blur
	constexpr int32 kEdge = 4, kEach = 8;
	constexpr int32 kSide = (sd::Qr::kSize + 2 * kEdge) * kEach;
	const sd::Qr Qr(TCHAR_TO_UTF8(*PhoneAt));
	TArray<FColor> Dots;
	Dots.SetNumUninitialized(kSide * kSide);
	for (int32 y = 0; y < kSide; ++y)
	{
		for (int32 x = 0; x < kSide; ++x)
		{
			const int32 X = x / kEach - kEdge, Y = y / kEach - kEdge;
			const bool bDark = X >= 0 && Y >= 0 && X < sd::Qr::kSize && Y < sd::Qr::kSize && Qr.dark(X, Y);
			Dots[y * kSide + x] = bDark ? FColor(0, 0, 0) : FColor(235, 235, 235);
		}
	}
	CodePicture = UTexture2D::CreateTransient(kSide, kSide, PF_B8G8R8A8, NAME_None,
		TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Dots.GetData()), Dots.Num() * sizeof(FColor)));
	CodePicture->SRGB = true;
	CodePicture->UpdateResource();
	Code->SetBrushResourceObject(CodePicture);
}

TArray<USDPadsPage::FEntry> USDPadsPage::Entries() const
{
	TArray<FEntry> Out;
	for (const sd::blue::Nearby& N : Radio::get().nearby())
	{
		if (Out.Num() < kEntries - 1) Out.Add({EDo::Pair, FString::Printf(TEXT("Connect %s"), UTF8_TO_TCHAR(N.name.c_str())), FString(), UTF8_TO_TCHAR(N.id.c_str())});
	}
	if (!Radio::get().links().empty()) Out.Add({EDo::Release, TEXT("Disconnect Joy-Con 2 and Pro 2"), FString(), FString()});
	return Out;
}

void USDPadsPage::Run(const FEntry& Entry)
{
	switch (Entry.Do)
	{
	case EDo::Pair: Radio::get().pair(TCHAR_TO_UTF8(*Entry.Id)); break;
	case EDo::Release: Radio::get().release(); break;
	}
}

bool USDPadsPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	const TArray<FEntry> All = Entries();
	Chosen = FMath::Clamp(Chosen, 0, FMath::Max(0, All.Num() - 1));
	switch (Input)
	{
	case ESDMenuInput::Up: Chosen = FMath::Max(Chosen - 1, 0); break;
	case ESDMenuInput::Down: Chosen = FMath::Min(Chosen + 1, FMath::Max(0, All.Num() - 1)); break;
	case ESDMenuInput::Confirm:
		if (All.IsValidIndex(Chosen)) Run(All[Chosen]);
		break;
	case ESDMenuInput::Back:
		if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return false;
	}
	Refresh();
	return true;
}

void USDPadsPage::Update(float DeltaTime, bool bOpen)
{
	if (bOpen != bWasOpen)
	{
		bWasOpen = bOpen;
		Radio::get().search(bOpen);
	}
	if (!bOpen) return;
	const FSDControls& C = FSDControls::Get();
	Turning = FMath::Fmod(Turning + DeltaTime, 2.f);
	for (int32 i = 0; i < kPads; ++i)
	{
		Lit[i] = i < C.PadCount() && C.PadHeldNow(i) ? 1.f : FMath::Max(0.f, Lit[i] - DeltaTime * 3.f);
	}
	Refresh();
}

void USDPadsPage::Refresh()
{
	const FSDControls& C = FSDControls::Get();
	auto Show = [](UWidget* W, bool bIt) { W->SetVisibility(bIt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); };
	const int32 Count = FMath::Min(C.PadCount(), kPads);
	Show(None, Count == 0);
	for (int32 i = 0; i < kPads; ++i)
	{
		const bool bIt = i < Count;
		for (UWidget* W : TArray<UWidget*>{Backs[i], Pictures[i], Names[i], Ways[i]}) Show(W, bIt);
		if (!bIt) continue;
		const FSDPadDevice& Pad = C.Pad(i);
		Pictures[i]->SetBrushResourceObject(PadPictures[int32(Pad.Kind())].Get());
		const FLinearColor Tint = FMath::Lerp(kWhite, kRed, Lit[i]);
		Pictures[i]->SetColorAndOpacity(Tint);
		SetText(Names[i], Pad.Name());
		SetTextColor(Names[i], Tint);
		const FSDPadDevice::EVia Via = Pad.Via();
		SetText(Ways[i], Via == FSDPadDevice::EVia::Phone ? *FString::Printf(TEXT("Wi-Fi, %d ms there and back"), Pad.TripMs()) : Via == FSDPadDevice::EVia::Cable ? TEXT("Cable") : Via == FSDPadDevice::EVia::Bluetooth ? TEXT("Bluetooth") : TEXT("Connected"));
	}
	const sd::blue::State Now = Radio::get().state();
	const bool bBusy = Now != sd::blue::State::NoBluetooth && Now != sd::blue::State::Failed;
	const FSDSwitch2Pads::EHalf Half = FSDSwitch2Pads::Get().Lonely();   // (one Joy-Con is there: it wants the other)
	const bool bHalf = Half != FSDSwitch2Pads::EHalf::None && Now != sd::blue::State::Connecting && bBusy;
	SetText(Status, (bHalf ? FString::Printf(TEXT("%s Joy-Con ready. Now hold SYNC on the %s one"), Half == FSDSwitch2Pads::EHalf::Left ? TEXT("Left") : TEXT("Right"),
		Half == FSDSwitch2Pads::EHalf::Left ? TEXT("right") : TEXT("left")) : FString(StatusOf(Now))) + (bBusy ? FString::ChrN(1 + int32(Turning * 1.5f), TEXT('.')) : FString()));
	SetTextColor(Status, bHalf || Now == sd::blue::State::Connecting ? kRed : bBusy ? kWhite : kGrey);
	const TArray<FEntry> All = Entries();
	Chosen = FMath::Clamp(Chosen, 0, FMath::Max(0, All.Num() - 1));
	for (int32 i = 0; i < kEntries; ++i)
	{
		const bool bIt = All.IsValidIndex(i);
		Bars[i]->SetBrushColor(bIt && i == Chosen ? kRed : FLinearColor::Transparent);
		SetText(Lines[i], bIt ? All[i].Text : FString());
		SetText(Values[i], bIt ? All[i].Value : FString());
		SetTextColor(Lines[i], i == Chosen ? kRed : kWhite);
		SetTextColor(Values[i], i == Chosen ? kWhite : kGrey);
	}
}
