#include "SDProfileSheet.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "SDEmblemColumn.h"
#include "SDFiles.h"
#include "SDTitlePage.h"

using sd::story::GauntletRun;
using sd::story::PastMatch;
using sd::story::Score;
using namespace SDTitleLook;

namespace
{
	constexpr double kGap = 16.0;
	constexpr double kX = USDProfileSheet::kLeftWidth + 40.0;                 // the right half ...
	constexpr double kWide = USDProfileSheet::kWidth - kX;
	constexpr double kHalf = (kWide - kGap) / 2;
	constexpr double kPad = 24.0;
	// ... its rows, from the top
	constexpr double kTilesY = 0.0, kTilesHigh = 146.0;
	constexpr double kModesY = kTilesY + kTilesHigh + kGap, kModesHigh = 252.0;
	constexpr double kFightersY = kModesY + kModesHigh + kGap, kFightersHigh = 172.0;
	constexpr double kLastY = kFightersY + kFightersHigh + kGap, kLastHigh = USDProfileSheet::kHeight - kLastY;
	constexpr double kFace = 124.0;

	const FLinearColor kTrack(1.f, 1.f, 1.f, 0.1f);
	const FLinearColor kDim(0.33f, 0.33f, 0.35f);
	const FLinearColor kLight(0.8f, 0.8f, 0.82f);

	FSlateFontInfo Small() { return USDHudPart::Font(13); }        // a panel's heading
	FSlateFontInfo Line(int32 Size = 18) { return USDHudPart::Font(Size); }

	FSlateBrush BrushOf(UTexture2D* Picture)
	{
		FSlateBrush Brush;
		if (Picture)
		{
			Brush.SetResourceObject(Picture);
			Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		return Brush;
	}

	// a dark panel with its heading and a short red line over it
	void Panel(const FSDHudCanvas& C, double X, double Y, double W, double H, const TCHAR* Heading)
	{
		C.Box(FVector2D(X, Y), FVector2D(W, H), kPanel);
		C.Box(FVector2D(X, Y), FVector2D(W, 1.0), FLinearColor(1.f, 1.f, 1.f, 0.12f), 1);
		C.Box(FVector2D(X, Y), FVector2D(34.0, 3.0), kDeepRed, 2);
		FSlateFontInfo F = Small();
		F.LetterSpacing = 140;
		C.Text(Heading, F, FVector2D(X + kPad, Y + 18.0), kGrey);
	}

	// how much of them was won, as a thin bar
	void Bar(const FSDHudCanvas& C, double X, double Y, double W, const Score& S, float Grown, double Thick = 5.0)
	{
		C.Box(FVector2D(X, Y), FVector2D(W, Thick), kTrack, 1);
		if (S.fights) C.Box(FVector2D(X, Y), FVector2D(W * S.wins / S.fights * Grown, Thick), kDeepRed, 2);
	}

	FString Won(const Score& S) { return S.fights ? FString::Printf(TEXT("%d / %d"), S.wins, S.fights) : FString(TEXT("-")); }

	const TCHAR* ModeName(const std::string& Mode)
	{
		return Mode == "gauntlet" ? TEXT("Conquest") : Mode == "versus" ? TEXT("vs Guest") : Mode == "online" ? TEXT("Online") : TEXT("vs CPU");
	}
}

void USDProfileSheet::Init(const TArray<FSDCharacterInfo>& InFighters)
{
	for (const FSDCharacterInfo& Info : InFighters)
	{
		UTexture2D* Small = Info.IsPlayable() ? USDEmblemColumn::PictureOf(Info.Id) : nullptr;
		if (!Small)
		{
			continue;
		}
		UTexture2D* Tall = FImageUtils::ImportFileAsTexture2D(FSDFiles::At(TEXT("ui/portraits") / (Info.Id + TEXT(".jpg"))));
		Kept.Add(Small);
		Kept.Add(Tall);
		Fighters.Add(Info);
		Faces.Add(BrushOf(Small));
		Portraits.Add(BrushOf(Tall));
	}
}

void USDProfileSheet::Show(const sd::story::PlayerRecord& InRecord, const FString& InName, UTexture2D* InFace)
{
	Record = InRecord;
	Name = InName;
	KeptFace = InFace;
	Face = BrushOf(InFace);
}

int32 USDProfileSheet::IndexOf(const std::string& Id) const
{
	const FString Wanted = UTF8_TO_TCHAR(Id.c_str());
	return Fighters.IndexOfByPredicate([&](const FSDCharacterInfo& F) { return F.Id == Wanted; });
}

float USDProfileSheet::Grown(float After) const
{
	const float T = FMath::Clamp((Time - After) / 0.55f, 0.f, 1.f);
	return 1.f - FMath::Cube(1.f - T);
}

void USDProfileSheet::Draw(const FSDHudCanvas& Canvas) const
{
	DrawPlayer(Canvas);
	DrawNumbers(Canvas);
	DrawModes(Canvas);
	DrawSkills(Canvas);
	DrawFighters(Canvas);
	DrawLast(Canvas);
}

void USDProfileSheet::DrawPlayer(const FSDHudCanvas& C) const
{
	const std::string Most = Record.favourite();
	const int32 Shown = FMath::Max(0, IndexOf(Most.empty() ? std::string("oni") : Most));
	C.Box(FVector2D::ZeroVector, FVector2D(kLeftWidth, kHeight), FLinearColor(0.f, 0.f, 0.f, 0.92f));
	if (Portraits.IsValidIndex(Shown))
	{
		C.Image(Portraits[Shown], FVector2D::ZeroVector, FVector2D(kLeftWidth, kHeight), FLinearColor::White, 1);
	}
	C.Box(FVector2D::ZeroVector, FVector2D(kLeftWidth, 3.0), kDeepRed, 2);

	const FVector2D At(28.0, kButtonsTop - kFace - 32.0);
	C.Box(At - FVector2D(3.0), FVector2D(kFace + 6.0), FLinearColor(0.75f, 0.75f, 0.77f), 2);
	C.Box(At, FVector2D(kFace), FLinearColor(0.01f, 0.01f, 0.012f), 3);
	C.Image(Face, At, FVector2D(kFace), FLinearColor::White, 4);
	const double X = At.X + kFace + 26.0;
	FSlateFontInfo Big = Font(44);
	Big.LetterSpacing = 20;
	C.ShadowText(Name, Big, FVector2D(X, At.Y + 40.0), kWhite, FVector2D(0.0, 0.5));
	FSlateFontInfo Under = Font(15);
	Under.LetterSpacing = 120;
	const FString Words = Most.empty() ? FString(TEXT("NO MATCHES YET")) : FString::Printf(TEXT("MOSTLY PLAYS %s"), *Fighters[Shown].DisplayName().ToUpper());
	C.ShadowText(Words, Under, FVector2D(X, At.Y + 90.0), kGrey, FVector2D(0.0, 0.5));
}

void USDProfileSheet::DrawNumbers(const FSDHudCanvas& C) const
{
	const double W = (kWide - 3 * kGap) / 4;
	const float G = Grown();
	auto Count = [G](int32 N) { return FString::FromInt(FMath::RoundToInt(N * G)); };
	const FString Numbers[] = {Count(Record.all.fights), Record.all.fights ? Count(Record.winRate()) + TEXT("%") : FString(TEXT("-")),
		Count(Record.bestStreak), Count(Record.longest)};
	const TCHAR* Headings[] = {TEXT("MATCHES"), TEXT("WIN RATE"), TEXT("BEST STREAK"), TEXT("LONGEST COMBO")};
	const FString Notes[] = {FString::Printf(TEXT("%d won, %d lost"), Record.all.wins, Record.losses()), FString(),
		Record.streak > 1 ? FString::Printf(TEXT("%d in a row now"), Record.streak) : FString(TEXT("wins in a row")), FString(TEXT("hits"))};
	for (int32 i = 0; i < 4; ++i)
	{
		const double X = kX + i * (W + kGap);
		Panel(C, X, kTilesY, W, kTilesHigh, Headings[i]);
		C.Text(Numbers[i], Line(42), FVector2D(X + kPad, kTilesY + 78.0), kWhite, FVector2D(0.0, 0.5));
		C.Text(Notes[i], Font(14, false), FVector2D(X + kPad, kTilesY + 120.0), kGrey, FVector2D(0.0, 0.5));
	}
	// the win rate once more, as a ring
	const FVector2D Middle(kX + W + kGap + W - 62.0, kTilesY + 88.0);
	C.Ring(Middle, 33.f, 0.f, 1.f, 8.f, kTrack, 1);
	C.Ring(Middle, 33.f, 0.f, Record.winRate() / 100.f * G, 8.f, kDeepRed, 2);
}

void USDProfileSheet::DrawModes(const FSDHudCanvas& C) const
{
	Panel(C, kX, kModesY, kHalf, kModesHigh, TEXT("WINS BY MODE"));
	int32 r = 0;
	for (const char* Mode : {"gauntlet", "cpu", "versus", "online"})
	{
		const Score S = Record.in(Mode);
		const double Y = kModesY + 72.0 + 47.0 * r;
		C.Text(ModeName(Mode), Line(), FVector2D(kX + kPad, Y), S.fights ? kLight : kDim, FVector2D(0.0, 0.5));
		Bar(C, kX + 160.0, Y - 2.0, kHalf - 160.0 - 110.0, S, Grown(0.05f * ++r));
		C.Text(Won(S), Line(), FVector2D(kX + kHalf - kPad, Y), S.fights ? kWhite : kDim, FVector2D(1.0, 0.5));
	}
}

void USDProfileSheet::DrawSkills(const FSDHudCanvas& C) const
{
	const double X = kX + kHalf + kGap;
	Panel(C, X, kModesY, kHalf, kModesHigh, TEXT("SKILLS"));
	const int32 Best = Record.bestRun();
	const TPair<const TCHAR*, FString> Lines[] = {
		{TEXT("Best conquest"), Best ? FString::Printf(TEXT("%d of %d"), Best, GauntletRun::kFights) : FString(TEXT("-"))},
		{TEXT("Executions"), FString::FromInt(Record.executions)},
		{TEXT("Perfect blocks"), FString::FromInt(Record.perfects)},
		{TEXT("Throws escaped"), FString::FromInt(Record.escapes)}};
	int32 r = 0;
	for (const auto& [Label, Value] : Lines)
	{
		const double Y = kModesY + 72.0 + 47.0 * r++;
		C.Text(Label, Line(), FVector2D(X + kPad, Y), kLight, FVector2D(0.0, 0.5));
		C.Text(Value, Line(20), FVector2D(X + kHalf - kPad, Y), kWhite, FVector2D(1.0, 0.5));
		if (r < UE_ARRAY_COUNT(Lines)) C.Box(FVector2D(X + kPad, Y + 23.0), FVector2D(kHalf - 2 * kPad, 1.0), FLinearColor(1.f, 1.f, 1.f, 0.07f), 1);
	}
}

void USDProfileSheet::DrawFighters(const FSDHudCanvas& C) const
{
	Panel(C, kX, kFightersY, kWide, kFightersHigh, TEXT("WINS BY FIGHTER"));
	const double Step = (kWide - 2 * kPad + 18.0) / FMath::Max(1, Fighters.Num());
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		const Score S = Record.with(TCHAR_TO_UTF8(*Fighters[i].Id));
		const FVector2D At(kX + kPad + i * Step, kFightersY + 58.0);
		const float Seen = S.fights ? 1.f : 0.35f;   // (never played: fainter)
		C.Image(Faces[i], At, FVector2D(68.0), FLinearColor(Seen, Seen, Seen, 1.f), 1);
		C.Text(Fighters[i].DisplayName().ToUpper(), Font(14), At + FVector2D(80.0, 18.0), S.fights ? kGrey : kDim, FVector2D(0.0, 0.5));
		C.Text(Won(S), Line(19), At + FVector2D(80.0, 47.0), S.fights ? kWhite : kDim, FVector2D(0.0, 0.5));
		Bar(C, At.X, At.Y + 80.0, Step - 18.0, S, Grown(0.05f * i));
	}
}

void USDProfileSheet::DrawLast(const FSDHudCanvas& C) const
{
	Panel(C, kX, kLastY, kWide, kLastHigh, TEXT("LAST MATCHES"));
	const double Step = (kWide - 2 * kPad + 14.0) / double(sd::story::PlayerRecord::kLast);
	const double W = Step - 14.0, Y = kLastY + 54.0;
	if (Record.last.empty())
	{
		C.Text(TEXT("Your next matches are listed here."), Font(17, false), FVector2D(kX + kPad, Y + 40.0), kGrey, FVector2D(0.0, 0.5));
		return;
	}
	for (size_t i = 0; i < Record.last.size(); ++i)
	{
		const PastMatch& M = Record.last[i];
		const double X = kX + kPad + i * Step;
		const int32 Who[2] = {IndexOf(M.fighter), IndexOf(M.foe)};
		for (int32 k = 0; k < 2; ++k)
		{
			// (the one who lost is darker)
			const float Seen = (k == 0) == M.won ? 1.f : 0.35f;
			const FVector2D At(X + k * (W / 2 + 1.0), Y);
			if (Faces.IsValidIndex(Who[k])) C.Image(Faces[Who[k]], At, FVector2D(W / 2 - 1.0), FLinearColor(Seen, Seen, Seen, 1.f), 1);
			else C.Box(At, FVector2D(W / 2 - 1.0), kTrack, 1);
		}
		const double Under = Y + W / 2 + 6.0;
		C.Box(FVector2D(X, Under), FVector2D(W, 3.0), M.won ? kDeepRed : kTrack, 1);
		C.Text(M.won ? TEXT("WON") : TEXT("LOST"), Font(14), FVector2D(X, Under + 18.0), M.won ? kWhite : kGrey, FVector2D(0.0, 0.5));
		C.Text(ModeName(M.against), Font(13, false), FVector2D(X + W, Under + 18.0), kDim, FVector2D(1.0, 0.5));
	}
}
