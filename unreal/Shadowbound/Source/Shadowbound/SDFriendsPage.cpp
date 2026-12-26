#include "SDFriendsPage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformApplicationMisc.h"
#include "SDDatabase.h"
#include "SDEmblemColumn.h"
#include "SDFriends.h"
#include "SDOnline.h"
#include "SDTitleWidget.h"

using sd::story::Friend;
using namespace SDTitleLook;

namespace
{
	constexpr double kBand = 118.0, kHead = 44.0, kFoot = 44.0;
	constexpr double kFirst = kBand + 16.0 + kHead;
	constexpr double kStep = (USDFriendsSheet::kHeight - kFirst - kFoot) / USDFriendsSheet::kRows, kHigh = kStep - 6.0;
	// (the columns: name and state by their left end, the numbers by their right)
	constexpr double kName = 124.0, kState = 440.0, kWins = 860.0, kRate = 1000.0, kScore = 1150.0;
	constexpr double kButtonWide = 200.0, kButtonHigh = 46.0;
	const FLinearColor kLight(0.75f, 0.75f, 0.77f);
	const FLinearColor kHere(0.2f, 0.62f, 0.3f);

	FSlateFontInfo Spaced(int32 Size, int32 By)
	{
		FSlateFontInfo F = USDHudPart::Font(Size);
		F.LetterSpacing = By;
		return F;
	}

	FString Ago(double Seconds)
	{
		const int32 Minutes = FMath::Max(1, int32(Seconds / 60.0)), Hours = Minutes / 60, Days = Hours / 24;
		return Days ? FString::Printf(TEXT("%d %s ago"), Days, Days == 1 ? TEXT("day") : TEXT("days")) : Hours ? FString::Printf(TEXT("%d h ago"), Hours) : FString::Printf(TEXT("%d min ago"), Minutes);
	}
}

void USDFriendsSheet::Init(const TArray<FSDCharacterInfo>& InFighters)
{
	for (const FSDCharacterInfo& Info : InFighters)
	{
		if (UTexture2D* Picture = Info.IsPlayable() ? USDEmblemColumn::PictureOf(Info.Id) : nullptr)
		{
			Kept.Add(Picture);
			FSlateBrush& Brush = Faces.Add(Info.Id);
			Brush.SetResourceObject(Picture);
			Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}
}

void USDFriendsSheet::Show(const std::vector<Friend>& InFriends, int32 InRow, int32 InButton, const TArray<FString>& InButtons)
{
	Friends = InFriends;
	Row = InRow, Button = InButton, Buttons = InButtons;
	// (the one chosen stays in the picture)
	Top = FMath::Clamp(Top, FMath::Max(0, Row - kRows), FMath::Max(0, Row - 1));
	Top = FMath::Clamp(Top, 0, FMath::Max(0, int32(Friends.size()) - kRows));
}

void USDFriendsSheet::DrawButtons(const FSDHudCanvas& C, double Mid) const
{
	for (int32 b = 0; b < Buttons.Num(); ++b)
	{
		const double X = kWidth - 20.0 - (Buttons.Num() - b) * (kButtonWide + 10.0) + 10.0;
		const bool bThis = b == Button;
		C.Box(FVector2D(X, Mid - kButtonHigh / 2), FVector2D(kButtonWide, kButtonHigh), bThis ? kDeepRed : FLinearColor(1.f, 1.f, 1.f, 0.08f), 2);
		C.Text(Buttons[b], Font(18), FVector2D(X + kButtonWide / 2, Mid), bThis ? kWhite : kLight, FVector2D(0.5, 0.5));
	}
}

void USDFriendsSheet::DrawFriend(const FSDHudCanvas& C, const Friend& One, double Y, bool bChosen) const
{
	const USDFriends* All = USDFriends::Get(this);
	const double Clock = All ? All->Clock() : 0.0, Mid = Y + kHigh / 2;
	const bool bFriend = One.state == Friend::State::Friends, bHere = One.isHere(Clock);
	C.Box(FVector2D(0.0, Y), FVector2D(kWidth, kHigh), bChosen ? FLinearColor(0.055f, 0.006f, 0.005f, 0.94f) : kPanel);
	if (bChosen) C.Box(FVector2D(0.0, Y), FVector2D(4.0, kHigh), kRed, 2);
	const float Seen = bHere || !bFriend ? 1.f : 0.5f;
	if (const FSlateBrush* Face = Faces.Find(UTF8_TO_TCHAR(One.line.fighter.c_str()))) C.Image(*Face, FVector2D(44.0, Mid - 27.0), FVector2D(54.0), FLinearColor(Seen, Seen, Seen), 2);
	const FString Code = UTF8_TO_TCHAR(sd::story::code::shown(One.code).c_str());
	C.Text(One.line.name.empty() ? Code : FString(UTF8_TO_TCHAR(One.line.name.c_str())), Font(21), FVector2D(kName, Mid), kWhite, FVector2D(0.0, 0.5));
	const FString State = One.state == Friend::State::Asks ? TEXT("Wants to be your friend") : One.state == Friend::State::Asked ? TEXT("Has not added you yet")
		: !One.room.empty() ? TEXT("Waits in an online room") : bHere ? TEXT("Playing now") : One.seen > 0.0 ? Ago(Clock - One.seen) : TEXT("Not seen yet");
	if (bHere) C.Circle(FVector2D(kState - 18.0, Mid), 10.f, kHere, 2);
	C.Text(State, Font(17, false), FVector2D(kState, Mid), bHere || One.state == Friend::State::Asks ? kWhite : kGrey, FVector2D(0.0, 0.5));
	if (!One.line.name.empty() && One.line.fights > 0)
	{
		C.Text(FString::FromInt(One.line.wins), Font(18), FVector2D(kWins, Mid), kLight, FVector2D(1.0, 0.5));
		C.Text(FString::Printf(TEXT("%d%%"), One.line.winRate()), Font(18), FVector2D(kRate, Mid), kLight, FVector2D(1.0, 0.5));
		C.Text(FString::FromInt(One.line.score), Font(22), FVector2D(kScore, Mid), kWhite, FVector2D(1.0, 0.5));
	}
	if (bChosen) DrawButtons(C, Mid);
}

void USDFriendsSheet::Draw(const FSDHudCanvas& C) const
{
	const USDDatabase* Base = USDDatabase::Get(this);
	const USDFriends* All = USDFriends::Get(this);
	if (!Base || !All)
	{
		return;
	}
	// the player's own
	C.Box(FVector2D::ZeroVector, FVector2D(kWidth, kBand), Row == 0 ? FLinearColor(0.05f, 0.006f, 0.005f, 0.94f) : kPanel);
	if (Row == 0) C.Box(FVector2D::ZeroVector, FVector2D(4.0, kBand), kRed, 2);
	C.Text(TEXT("YOUR FRIEND CODE"), Spaced(13, 140), FVector2D(44.0, 34.0), kGrey, FVector2D(0.0, 0.5));
	C.Text(UTF8_TO_TCHAR(sd::story::code::shown(Base->Code()).c_str()), Spaced(40, 160), FVector2D(42.0, 76.0), kWhite, FVector2D(0.0, 0.5));
	C.Text(TEXT("Tell it to a friend, and add theirs."), Font(17, false), FVector2D(560.0, 78.0), kGrey, FVector2D(0.0, 0.5));
	if (Row == 0) DrawButtons(C, kBand / 2);

	const double Head = kBand + 16.0 + 20.0;
	if (!Friends.empty())
	{
		C.Text(TEXT("PLAYER"), Spaced(13, 140), FVector2D(kName, Head), kGrey, FVector2D(0.0, 0.5));
		for (const auto& [Name, X] : {TPair<const TCHAR*, double>(TEXT("WINS"), kWins), TPair<const TCHAR*, double>(TEXT("WIN RATE"), kRate), TPair<const TCHAR*, double>(TEXT("SCORE"), kScore)})
		{
			C.Text(Name, Spaced(13, 140), FVector2D(X, Head), kGrey, FVector2D(1.0, 0.5));
		}
	}
	for (int32 r = 0; r < kRows; ++r)
	{
		const int32 i = Top + r;
		const double Y = kFirst + r * kStep;
		if (i < int32(Friends.size())) DrawFriend(C, Friends[size_t(i)], Y, Row == i + 1);
		else C.Box(FVector2D(0.0, Y), FVector2D(kWidth, kHigh), FLinearColor(0.f, 0.f, 0.f, 0.3f));
	}
	if (Friends.empty())
	{
		C.Text(TEXT("Nobody here yet."), Font(26), FVector2D(kWidth / 2, kFirst + 2.0 * kStep), kWhite, FVector2D(0.5, 0.5));
		C.Text(TEXT("You are friends once each of you has added the other's code."), Font(18, false), FVector2D(kWidth / 2, kFirst + 2.0 * kStep + 44.0), kGrey, FVector2D(0.5, 0.5));
	}
	const USDFriends::EState State = All->State();
	const FString Foot = SaidFor > 0.f ? Said : State == USDFriends::EState::Off ? FString(TEXT("Friends need the internet, and this game has no address for it."))
		: State == USDFriends::EState::Failed ? FString(TEXT("Your friends can't be reached right now."))
		: State == USDFriends::EState::Asking ? FString(TEXT("Asking how your friends are ...")) : FString(TEXT("A friend who waits in an online room can be joined from here."));
	C.Text(Foot, Font(15, false), FVector2D(0.0, kHeight - 16.0), SaidFor > 0.f ? kWhite : kGrey, FVector2D(0.0, 0.5));
}

// ---- the page

void USDFriendsPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.45f), kTopLeft, FVector2D(960.0, 540.0), FVector2D(8000.0, 4000.0));
	Sheet = WidgetTree->ConstructWidget<USDFriendsSheet>(USDFriendsSheet::StaticClass());
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Sheet);
	Slot->SetPosition(FVector2D(kMargin + kIndent, 150.0));
	Slot->SetSize(FVector2D(USDFriendsSheet::kWidth, USDFriendsSheet::kHeight));
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		Sheet->Init(GI->GetRoster());
	}
}

void USDFriendsPage::OnOpened()
{
	Row = Button = 0;
	bSure = false;
	Refresh();
}

void USDFriendsPage::Update(float DeltaTime, bool bOpen)
{
	if (bOpen != bWatching)
	{
		bWatching = bOpen;
		if (USDFriends* All = USDFriends::Get(this)) All->Watch(bOpen);
	}
	if (bOpen)
	{
		Sheet->Advance(DeltaTime);
		Refresh();
	}
}

const Friend* USDFriendsPage::Chosen() const
{
	return Row > 0 && Row <= int32(Friends.size()) ? &Friends[size_t(Row - 1)] : nullptr;
}

TArray<USDFriendsPage::EDo> USDFriendsPage::Choices() const
{
	const Friend* One = Chosen();
	if (!One) return {EDo::Add, EDo::Copy};
	if (One->state == Friend::State::Asks) return {EDo::Accept, EDo::Remove};
	if (!One->room.empty()) return {EDo::Join, EDo::Remove};
	return {EDo::Remove};
}

void USDFriendsPage::Refresh()
{
	// (the list is made anew all the time: the same one stays chosen wherever they are on it now)
	const std::string Was = Chosen() ? Chosen()->code : std::string();
	if (const USDFriends* All = USDFriends::Get(this)) Friends = All->Shown();
	if (!Was.empty())
	{
		const auto At = std::find_if(Friends.begin(), Friends.end(), [&](const Friend& F) { return F.code == Was; });
		Row = At == Friends.end() ? FMath::Min(Row, int32(Friends.size())) : int32(At - Friends.begin()) + 1;
	}
	const TArray<EDo> All = Choices();
	Button = FMath::Clamp(Button, 0, All.Num() - 1);
	TArray<FString> Names;
	for (const EDo What : All)
	{
		const bool bAsks = Chosen() && Chosen()->state == Friend::State::Asks;
		Names.Add(What == EDo::Add ? TEXT("Add a friend") : What == EDo::Copy ? TEXT("Copy my code") : What == EDo::Accept ? TEXT("Accept") : What == EDo::Join ? TEXT("Join") : bSure ? TEXT("Really?") : bAsks ? TEXT("Decline") : TEXT("Remove"));
	}
	Sheet->Show(Friends, Row, Button, Names);
}

void USDFriendsPage::Do(EDo What)
{
	USDFriends* All = USDFriends::Get(this);
	const Friend* One = Chosen();
	const FString Code = One ? FString(UTF8_TO_TCHAR(One->code.c_str())) : FString();
	switch (What)
	{
	case EDo::Add:
		if (TitleScreen) TitleScreen->OpenFriendCode();
		return;
	case EDo::Copy:
		if (const USDDatabase* Base = USDDatabase::Get(this))
		{
			FPlatformApplicationMisc::ClipboardCopy(UTF8_TO_TCHAR(sd::story::code::shown(Base->Code()).c_str()));
			Sheet->Say(TEXT("Copied. Paste it to your friend."));
		}
		return;
	case EDo::Accept:
		if (All && One && All->Add(Code)) Sheet->Say(TEXT("You are friends now."));
		return;
	case EDo::Join:
		if (USDOnline* Online = One ? USDOnline::Get(this) : nullptr; Online && Online->JoinRoom(UTF8_TO_TCHAR(One->room.c_str())) && TitleScreen)
		{
			TitleScreen->OpenOnline();
		}
		return;
	case EDo::Remove:
		if (!bSure)
		{
			bSure = true;
			return;
		}
		bSure = false;
		if (All && One) All->Remove(std::string(One->code));
		return;
	}
}

bool USDFriendsPage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	const bool bWasSure = bSure;
	if (Input != ESDMenuInput::Confirm) bSure = false;
	switch (Input)
	{
	case ESDMenuInput::Up: Row = FMath::Max(0, Row - 1); Button = 0; break;
	case ESDMenuInput::Down: Row = FMath::Min(int32(Friends.size()), Row + 1); Button = 0; break;
	case ESDMenuInput::Left: --Button; break;
	case ESDMenuInput::Right: ++Button; break;
	case ESDMenuInput::Confirm: Do(Choices()[Button]); break;
	case ESDMenuInput::Back:
		if (!bWasSure && TitleScreen)
		{
			TitleScreen->OpenProfile();
			return true;
		}
		break;
	default: return false;
	}
	Refresh();
	return true;
}
