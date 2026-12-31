#include "SDTrophyPage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/Texture2D.h"
#include "SDEmblemColumn.h"
#include "SDGameInstance.h"
#include "SDLeaderboard.h"
#include "SDProfile.h"
#include "SDSounds.h"
#include "SDTitleWidget.h"
#include "SDTrophyLook.h"

using sd::story::BoardLine;
using sd::story::Trophy;
using sd::story::trophies;
using namespace SDTitleLook;

namespace
{
	constexpr double kTop = 150.0;
	constexpr double kGap = 14.0;
	constexpr double kHead = 82.0;        // the band over the table
	const FLinearColor kTrack(1.f, 1.f, 1.f, 0.1f);
	const FLinearColor kDim(0.33f, 0.33f, 0.35f);

	template <class T>
	T* AddSheet(USDTitlePage* Page, UWidgetTree* Tree, UCanvasPanel* Root)
	{
		T* Sheet = Tree->ConstructWidget<T>(T::StaticClass());
		UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Sheet);
		Slot->SetPosition(FVector2D(kMargin + kIndent, kTop));
		Slot->SetSize(FVector2D(T::kWidth, T::kHeight));
		return Sheet;
	}

	FSlateFontInfo Spaced(int32 Size, int32 By)
	{
		FSlateFontInfo F = USDHudPart::Font(Size);
		F.LetterSpacing = By;
		return F;
	}

	void Bar(const FSDHudCanvas& C, const FVector2D& At, double W, double Done, const FLinearColor& Colour, double Thick = 5.0)
	{
		C.Box(At, FVector2D(W, Thick), kTrack, 1);
		if (Done > 0.0) C.Box(At, FVector2D(W * FMath::Min(1.0, Done), Thick), Colour, 2);
	}

	const sd::story::PlayerRecord* RecordOf(const UObject* From)
	{
		const USDProfile* Profile = USDProfile::Get(From);
		return Profile ? &Profile->Record() : nullptr;
	}
}

// ---- the trophies

void USDTrophySheet::Choose(int32 Index)
{
	Chosen = Index;
	const int32 Row = Index / kAcross;
	Top = FMath::Clamp(Top, Row - kDown + 1, Row);
}

void USDTrophySheet::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	Slid = FMath::FInterpTo(Slid, float(Top), DeltaSeconds, 14.f);
}

void USDTrophySheet::Draw(const FSDHudCanvas& C) const
{
	const std::vector<Trophy>& All = trophies();
	const int32 Won = sd::story::trophiesWon(Record);
	const float Grown = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Time / 0.6f, 0.f, 1.f), 3.f);
	C.Box(FVector2D::ZeroVector, FVector2D(kWidth, kHead - kGap), kPanel);
	C.Box(FVector2D::ZeroVector, FVector2D(4.0, kHead - kGap), kDeepRed, 1);
	C.Text(FString::Printf(TEXT("%d / %d"), Won, int32(All.size())), Font(30), FVector2D(28.0, 34.0), kWhite, FVector2D(0.0, 0.5));
	Bar(C, FVector2D(200.0, 31.0), kWidth - 200.0 - 210.0, double(Won) / All.size() * Grown, kDeepRed, 6.0);
	C.Text(FString::Printf(TEXT("%d POINTS"), sd::story::trophyPoints(Record)), Spaced(17, 80), FVector2D(kWidth - 28.0, 34.0), kGrey, FVector2D(1.0, 0.5));

	const double W = (kWidth - (kAcross - 1) * kGap) / kAcross;
	const double Step = (kHeight - kHead + kGap) / kDown, H = Step - kGap;
	for (int32 i = 0; i < int32(All.size()); ++i)
	{
		const double Row = i / kAcross - Slid;
		if (Row < -0.5 || Row > kDown - 0.5)
		{
			continue;
		}
		const Trophy& T = All[size_t(i)];
		const FVector2D At((i % kAcross) * (W + kGap), kHead + Row * Step);
		const int32 Done = T.progress(Record);
		const bool bWon = Done >= T.goal, bHere = i == Chosen;
		C.Box(At, FVector2D(W, H), bHere ? FLinearColor(0.2f, 0.012f, 0.01f, 0.92f) : kPanel);
		if (bHere) C.Box(At, FVector2D(4.0, H), kRed, 2);
		SDTrophyLook::Cup(C, At + FVector2D(62.0, H / 2), 76.0, T.rank, float(Done) / T.goal * Grown);
		const double X = At.X + 118.0;
		C.Text(UTF8_TO_TCHAR(T.name), Font(18), FVector2D(X, At.Y + 30.0), bWon ? kWhite : FLinearColor(0.62f, 0.62f, 0.64f), FVector2D(0.0, 0.5));
		C.Text(UTF8_TO_TCHAR(T.how), Font(14, false), FVector2D(X, At.Y + 57.0), kGrey, FVector2D(0.0, 0.5));
		C.Text(SDTrophyLook::RankName(T.rank), Spaced(12, 140), FVector2D(X, At.Y + 83.0), bWon ? SDTrophyLook::Metal(T.rank) * 1.5f : kDim, FVector2D(0.0, 0.5));
		C.Text(bWon ? FString(TEXT("DONE")) : FString::Printf(TEXT("%d / %d"), Done, T.goal), Font(14), FVector2D(At.X + W - 20.0, At.Y + 83.0), bWon ? kWhite : kGrey, FVector2D(1.0, 0.5));
	}
	// where in the table this is
	const int32 Rows = (int32(All.size()) + kAcross - 1) / kAcross;
	if (Rows > kDown)
	{
		const double Long = kHeight - kHead;
		C.Box(FVector2D(kWidth + 12.0, kHead), FVector2D(3.0, Long), kTrack, 1);
		C.Box(FVector2D(kWidth + 12.0, kHead + Long * Slid / Rows), FVector2D(3.0, Long * kDown / Rows), kGrey, 2);
	}
}

void USDTrophyPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.45f), kTopLeft, FVector2D(960.0, 540.0), FVector2D(8000.0, 4000.0));
	Sheet = AddSheet<USDTrophySheet>(this, WidgetTree, Root);
}

void USDTrophyPage::OnOpened()
{
	if (const sd::story::PlayerRecord* Record = RecordOf(this))
	{
		Sheet->Show(*Record);
	}
	Sheet->Choose(Chosen);
}

void USDTrophyPage::Update(float DeltaTime, bool bOpen)
{
	if (bOpen)
	{
		Sheet->Advance(DeltaTime);
	}
}

bool USDTrophyPage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	const int32 Count = int32(trophies().size()), Was = Chosen;
	switch (Input)
	{
	case ESDMenuInput::Left: if (Chosen % USDTrophySheet::kAcross > 0) --Chosen; break;
	case ESDMenuInput::Right: if (Chosen % USDTrophySheet::kAcross < USDTrophySheet::kAcross - 1 && Chosen + 1 < Count) ++Chosen; break;
	case ESDMenuInput::Up: if (Chosen >= USDTrophySheet::kAcross) Chosen -= USDTrophySheet::kAcross; break;
	case ESDMenuInput::Down:
		if (Chosen / USDTrophySheet::kAcross < (Count - 1) / USDTrophySheet::kAcross) Chosen = FMath::Min(Count - 1, Chosen + USDTrophySheet::kAcross);
		break;
	case ESDMenuInput::Back: if (TitleScreen) TitleScreen->OpenProfile(); return true;
	default: return false;
	}
	Sheet->Choose(Chosen);
	return Chosen != Was;
}

// ---- the leaderboard

void USDBoardSheet::Init(const TArray<FSDCharacterInfo>& InFighters)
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

void USDBoardSheet::Begin()
{
	Time = 0.f;
	// (the player's own line in the picture)
	const USDLeaderboard* Board = USDLeaderboard::Get(this);
	Top = Board ? FMath::Max(0, Board->Lines().placeOf(Board->Mine()) - kRows / 2 - 1) : 0;
	Scroll(0);
}

void USDBoardSheet::Scroll(int32 By)
{
	const USDLeaderboard* Board = USDLeaderboard::Get(this);
	Top = FMath::Clamp(Top + By, 0, FMath::Max(0, Board ? int32(Board->Lines().lines().size()) - kRows : 0));
}

void USDBoardSheet::Draw(const FSDHudCanvas& C) const
{
	const USDLeaderboard* Board = USDLeaderboard::Get(this);
	if (!Board)
	{
		return;
	}
	const std::vector<BoardLine>& Lines = Board->Lines().lines();
	constexpr double kFoot = 44.0, kHeading = 44.0;
	const double Step = (kHeight - kFoot - kHeading) / kRows, H = Step - 6.0;
	// (the columns: where their words are, by their right end but for the first two)
	constexpr double kPlace = 74.0, kName = 178.0, kWins = 850.0, kRate = 1020.0, kRun = 1190.0, kCups = 1370.0, kScore = 1600.0;
	const TPair<const TCHAR*, double> Columns[] = {{TEXT("WINS"), kWins}, {TEXT("WIN RATE"), kRate}, {TEXT("DUELS"), kRun}, {TEXT("TROPHIES"), kCups}, {TEXT("SCORE"), kScore}};
	C.Text(TEXT("PLAYER"), Spaced(13, 140), FVector2D(kName, 20.0), kGrey, FVector2D(0.0, 0.5));
	for (const auto& [Name, X] : Columns) C.Text(Name, Spaced(13, 140), FVector2D(X, 20.0), kGrey, FVector2D(1.0, 0.5));
	for (int32 r = 0; r < kRows; ++r)
	{
		const int32 i = Top + r;
		const double Y = kHeading + r * Step, Mid = Y + H / 2;
		const bool bThere = i < int32(Lines.size());
		const bool bMine = bThere && Lines[size_t(i)].id == Board->Mine();
		C.Box(FVector2D(0.0, Y), FVector2D(kWidth, H), bMine ? FLinearColor(0.2f, 0.012f, 0.01f, 0.92f) : bThere ? kPanel : FLinearColor(0.f, 0.f, 0.f, 0.3f));
		if (!bThere)
		{
			continue;
		}
		const BoardLine& L = Lines[size_t(i)];
		if (bMine) C.Box(FVector2D(0.0, Y), FVector2D(4.0, H), kRed, 2);
		C.Text(FString::FromInt(i + 1), Font(i < 3 ? 26 : 19), FVector2D(kPlace, Mid), i < 3 ? kWhite : kGrey, FVector2D(1.0, 0.5));
		if (const FSlateBrush* Face = Faces.Find(UTF8_TO_TCHAR(L.fighter.c_str()))) C.Image(*Face, FVector2D(100.0, Mid - 27.0), FVector2D(54.0), FLinearColor::White, 2);
		C.Text(UTF8_TO_TCHAR(L.name.c_str()), Font(21), FVector2D(kName, Mid), kWhite, FVector2D(0.0, 0.5));
		const TPair<FString, double> Values[] = {{FString::FromInt(L.wins), kWins}, {FString::Printf(TEXT("%d%%"), L.winRate()), kRate},
			{L.run ? FString::FromInt(L.run) : FString(TEXT("-")), kRun}, {FString::FromInt(L.trophies), kCups}};
		for (const auto& [Value, X] : Values) C.Text(Value, Font(18), FVector2D(X, Mid), FLinearColor(0.75f, 0.75f, 0.77f), FVector2D(1.0, 0.5));
		C.Text(FString::FromInt(L.score), Font(24), FVector2D(kScore, Mid), kWhite, FVector2D(1.0, 0.5));
	}
	const USDLeaderboard::EState State = Board->State();
	const FString Foot = State == USDLeaderboard::EState::Asking ? TEXT("Asking for everyone's scores ...") : State == USDLeaderboard::EState::Failed ? TEXT("The leaderboard can't be reached. This is what is known here.")
		: State == USDLeaderboard::EState::Off ? TEXT("Not online yet: only this computer is on it.")
		: TEXT("Score: 5 a win, 2 an execution, 10 a rival in your best run of Duels, and your trophies.");
	C.Text(Lines.empty() ? FString(TEXT("Finish a match to be on it.")) : Foot, Font(15, false), FVector2D(0.0, kHeight - 16.0), kGrey, FVector2D(0.0, 0.5));
}

void USDBoardPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.45f), kTopLeft, FVector2D(960.0, 540.0), FVector2D(8000.0, 4000.0));
	Sheet = AddSheet<USDBoardSheet>(this, WidgetTree, Root);
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		Sheet->Init(GI->GetRoster());
	}
}

void USDBoardPage::OnOpened()
{
	if (USDLeaderboard* Board = USDLeaderboard::Get(this))
	{
		Board->Ask();
	}
	Sheet->Begin();
}

void USDBoardPage::Update(float DeltaTime, bool bOpen)
{
	if (bOpen)
	{
		Sheet->Advance(DeltaTime);
	}
}

bool USDBoardPage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Up: Sheet->Scroll(-1); return true;
	case ESDMenuInput::Down: Sheet->Scroll(1); return true;
	case ESDMenuInput::Back: if (TitleScreen) TitleScreen->OpenProfile(); return true;
	default: return false;
	}
}

// ---- the main menu's corner

void USDNextTrophyCard::Draw(const FSDHudCanvas& C) const
{
	const sd::story::PlayerRecord* Record = RecordOf(this);
	if (!Record)
	{
		return;
	}
	const Trophy* Next = SDTrophyLook::Next(*Record);
	const float Grown = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((Time - 0.3f) / 0.8f, 0.f, 1.f), 3.f);
	C.Box(FVector2D::ZeroVector, FVector2D(kWidth, kHeight), kPanel);
	C.Box(FVector2D::ZeroVector, FVector2D(34.0, 3.0), kDeepRed, 1);
	C.Text(Next ? TEXT("NEXT TROPHY") : TEXT("EVERY TROPHY WON"), Spaced(13, 140), FVector2D(22.0, 26.0), kGrey, FVector2D(0.0, 0.5));
	C.Text(FString::Printf(TEXT("%d / %d"), sd::story::trophiesWon(*Record), int32(trophies().size())), Font(15), FVector2D(kWidth - 22.0, 26.0), kWhite, FVector2D(1.0, 0.5));
	if (Next)
	{
		const int32 Done = Next->progress(*Record);
		SDTrophyLook::Cup(C, FVector2D(58.0, 86.0), 72.0, Next->rank, float(Done) / Next->goal * Grown);
		C.Text(UTF8_TO_TCHAR(Next->name), Font(19), FVector2D(112.0, 70.0), kWhite, FVector2D(0.0, 0.5));
		C.Text(UTF8_TO_TCHAR(Next->how), Font(14, false), FVector2D(112.0, 96.0), kGrey, FVector2D(0.0, 0.5));
	}
	C.Box(FVector2D(22.0, 134.0), FVector2D(kWidth - 44.0, 1.0), kTrack, 1);
	C.Text(TEXT("LEADERBOARD"), Spaced(13, 140), FVector2D(22.0, 155.0), kGrey, FVector2D(0.0, 0.5));
	const USDLeaderboard* Board = USDLeaderboard::Get(this);
	const int32 Place = Board ? Board->Lines().placeOf(Board->Mine()) : 0;
	const int32 Score = sd::story::Board::scoreOf(*Record);
	C.Text(Place > 0 && Board->State() == USDLeaderboard::EState::Ready ? FString::Printf(TEXT("#%d     %d points"), Place, Score) : FString::Printf(TEXT("%d points"), Score),
		Font(15), FVector2D(kWidth - 22.0, 155.0), kWhite, FVector2D(1.0, 0.5));
}

// ---- one just won

void USDTrophyNote::Tell(UObject* WorldContext, const std::vector<const Trophy*>& Won)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (Won.empty() || !World || !World->GetFirstPlayerController())
	{
		return;
	}
	USDTrophyNote* Note = CreateWidget<USDTrophyNote>(World->GetFirstPlayerController(), StaticClass());
	for (const Trophy* T : Won)
	{
		Note->Waiting.Add(T);
	}
	Note->SetVisibility(ESlateVisibility::HitTestInvisible);
	Note->AddToViewport(500);
	USDSounds::Play(WorldContext, TEXT("trophy"), 0.8f);
}

void USDTrophyNote::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	if (Time > kIn + kStay + kOut)
	{
		Time = 0.f;
		Waiting.RemoveAt(0);
		if (Waiting.IsEmpty())
		{
			RemoveFromParent();
			return;
		}
		USDSounds::Play(this, TEXT("trophy"), 0.8f);
	}
}

void USDTrophyNote::Draw(const FSDHudCanvas& C) const
{
	if (Waiting.IsEmpty())
	{
		return;
	}
	const Trophy& T = *Waiting[0];
	const float In = FMath::SmoothStep(0.f, kIn, Time) * (1.f - FMath::SmoothStep(kIn + kStay, kIn + kStay + kOut, Time));
	const FVector2D At(C.Size().X - (kWide + 40.0) * In, C.Size().Y - kHigh - 110.0);   // (clear of the bars and of a result's words)
	C.Box(At, FVector2D(kWide, kHigh), FLinearColor(0.004f, 0.004f, 0.006f, 0.94f));
	C.Box(At, FVector2D(4.0, kHigh), SDTrophyLook::Metal(T.rank), 1);
	FSDHudCanvas Over = C;
	Over.Shift += At;
	SDTrophyLook::Cup(Over, FVector2D(64.0, kHigh / 2), 76.0, T.rank, 1.f);
	Over.Text(TEXT("TROPHY WON"), Spaced(12, 180), FVector2D(122.0, 24.0), kGrey, FVector2D(0.0, 0.5));
	Over.Text(UTF8_TO_TCHAR(T.name), Font(21), FVector2D(122.0, 52.0), kWhite, FVector2D(0.0, 0.5));
	Over.Text(UTF8_TO_TCHAR(T.how), Font(14, false), FVector2D(122.0, 81.0), FLinearColor(0.7f, 0.7f, 0.72f), FVector2D(0.0, 0.5));
}
