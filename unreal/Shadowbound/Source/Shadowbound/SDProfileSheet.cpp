#include "SDProfileSheet.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "SDEmblemColumn.h"
#include "SDFiles.h"
#include "SDTitlePage.h"

using sd::story::DuelsRun;
using sd::story::PastMatch;
using sd::story::Score;
using namespace SDTitleLook;

namespace
{
	// the dark half ...
	constexpr double kX = 1010.0, kWide = 780.0, kGap = 60.0, kHalf = (kWide - kGap) / 2;
	// ... its rows, from the top
	constexpr double kNumbersY = 112.0;
	constexpr double kLinesY = 288.0, kLineStep = 41.0;
	constexpr double kFightersY = 520.0;
	constexpr double kLastY = 716.0;
	constexpr double kFace = 104.0;

	const FLinearColor kHair(1.f, 1.f, 1.f, 0.13f);
	const FLinearColor kTrack(1.f, 1.f, 1.f, 0.14f);
	const FLinearColor kDim(0.3f, 0.3f, 0.32f);
	const FLinearColor kLight(0.8f, 0.8f, 0.82f);
	const FVector2D kMiddle(0.5, 0.5);
	const FVector2D kRight(1.0, 0.5);

	FSlateFontInfo Spaced(int32 Size, int32 By)
	{
		FSlateFontInfo F = USDHudPart::Font(Size);
		F.LetterSpacing = By;
		return F;
	}

	FSlateBrush BrushOf(UTexture2D* Picture)
	{
		FSlateBrush Brush;
		Brush.DrawAs = Picture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
		if (Picture)
		{
			Brush.SetResourceObject(Picture);
			Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
		}
		return Brush;
	}

	// a thin line across the dark half, and the words under it
	void Head(const FSDHudCanvas& C, double X, double Y, double W, const TCHAR* Heading)
	{
		C.Box(FVector2D(X, Y), FVector2D(W, 1.0), kHair, 1);
		C.Text(Heading, Spaced(13, 160), FVector2D(X, Y + 22.0), kGrey, kLeft);
	}

	// how much of them was won
	void Bar(const FSDHudCanvas& C, double X, double Y, double W, const Score& S, float Grown)
	{
		C.Box(FVector2D(X, Y), FVector2D(W, 3.0), kTrack, 1);
		if (S.fights) C.Box(FVector2D(X, Y), FVector2D(W * S.wins / S.fights * Grown, 3.0), kRed, 2);
	}

	const TCHAR* ModeName(const std::string& Mode)
	{
		return Mode == "gauntlet" ? TEXT("Duels") : Mode == "versus" ? TEXT("vs Guest") : Mode == "online" ? TEXT("Online") : TEXT("vs CPU");
	}
}

void USDProfileSheet::Init(const TArray<FSDCharacterInfo>& InFighters)
{
	for (const FSDCharacterInfo& Info : InFighters)
	{
		if (UTexture2D* Small = Info.IsPlayable() ? USDEmblemColumn::PictureOf(Info.Id) : nullptr)
		{
			Kept.Add(Small);
			Fighters.Add(Info);
			Faces.Add(BrushOf(Small));
		}
	}
}

void USDProfileSheet::Show(const sd::story::PlayerRecord& InRecord, const FString& InName, UTexture2D* InFace)
{
	Record = InRecord;
	Name = InName;
	KeptFace = InFace;
	Face = BrushOf(InFace);
	const std::string Most = Record.favourite();
	const FString Wanted = Most.empty() ? FString(TEXT("oni")) : FString(UTF8_TO_TCHAR(Most.c_str()));
	if (Wanted != HeroOf)
	{
		HeroOf = Wanted;
		KeptHero = FImageUtils::ImportFileAsTexture2D(FSDFiles::At(TEXT("ui/heroes") / (Wanted + TEXT(".jpg"))));
		Hero = BrushOf(KeptHero);
	}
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
	Canvas.Box(FVector2D(-3000.0, -1500.0), FVector2D(8000.0, 4000.0), FLinearColor(0.f, 0.f, 0.f, Grown()));
	DrawPlayer(Canvas);
	DrawNumbers(Canvas);
	DrawLines(Canvas);
	DrawFighters(Canvas);
	DrawLast(Canvas);
}

void USDProfileSheet::DrawPlayer(const FSDHudCanvas& C) const
{
	// (they come in from the left a little)
	const float In = Grown(0.05f);
	C.Image(Hero, FVector2D(-40.0 * (1.f - In), 0.0), FVector2D(kWidth, kHeight), FLinearColor(In, In, In, In), 1);

	const FVector2D At(kMargin, 742.0);
	C.Image(Face, At, FVector2D(kFace), FLinearColor(1.f, 1.f, 1.f, In), 3);
	C.Box(At + FVector2D(0.0, kFace), FVector2D(kFace * In, 3.0), kRed, 3);
	const double X = At.X + kFace + 28.0;
	C.ShadowText(Name.ToUpper(), Spaced(Name.Len() > 11 ? 38 : 52, 60), FVector2D(X, At.Y + 38.0), kWhite, kLeft);
	const std::string Most = Record.favourite();
	const int32 Who = IndexOf(Most);
	const FString Words = Fighters.IsValidIndex(Who) ? FString::Printf(TEXT("PLAYS %s"), *Fighters[Who].DisplayName().ToUpper()) : FString(TEXT("NO MATCHES YET"));
	C.ShadowText(Words, Spaced(15, 160), FVector2D(X, At.Y + 86.0), kLight, kLeft);
}

void USDProfileSheet::DrawNumbers(const FSDHudCanvas& C) const
{
	const float G = Grown();
	const auto Count = [G](int32 N) { return FString::FromInt(FMath::RoundToInt(N * G)); };
	const TPair<FString, const TCHAR*> Numbers[] = {{Count(Record.all.wins), TEXT("WINS")}, {Record.all.fights ? Count(Record.winRate()) + TEXT("%") : FString(TEXT("-")), TEXT("WIN RATE")},
		{Count(Record.bestStreak), TEXT("BEST STREAK")}, {Count(Record.longest), TEXT("LONGEST COMBO")}};
	double X = kX;
	for (const auto& [Number, Label] : Numbers)
	{
		C.Text(Number, Font(58), FVector2D(X, kNumbersY + 48.0), kWhite, kLeft);
		C.Text(Label, Spaced(13, 160), FVector2D(X + 2.0, kNumbersY + 106.0), kGrey, kLeft);
		X += kWide / UE_ARRAY_COUNT(Numbers);
	}
}

void USDProfileSheet::DrawLines(const FSDHudCanvas& C) const
{
	Head(C, kX, kLinesY, kHalf, TEXT("WINS BY MODE"));
	int32 r = 0;
	for (const char* Mode : {"gauntlet", "cpu", "versus", "online"})
	{
		const Score S = Record.in(Mode);
		const double Y = kLinesY + 60.0 + kLineStep * r;
		C.Text(ModeName(Mode), Font(18), FVector2D(kX, Y), S.fights ? kLight : kDim, kLeft);
		Bar(C, kX + 122.0, Y, 130.0, S, Grown(0.05f * ++r));
		C.Text(S.fights ? FString::Printf(TEXT("%d of %d"), S.wins, S.fights) : FString(TEXT("-")), Font(18), FVector2D(kX + kHalf, Y), S.fights ? kWhite : kDim, kRight);
	}
	const double X = kX + kHalf + kGap;
	Head(C, X, kLinesY, kHalf, TEXT("SKILLS"));
	const int32 Best = Record.bestRun();
	const TPair<const TCHAR*, FString> Lines[] = {
		{TEXT("Best duels run"), Best ? FString::Printf(TEXT("%d of %d"), FMath::Min(Best, DuelsRun::kRivals), DuelsRun::kRivals) : FString(TEXT("-"))},
		{TEXT("Executions"), FString::FromInt(Record.executions)},
		{TEXT("Perfect blocks"), FString::FromInt(Record.perfects)},
		{TEXT("Throws escaped"), FString::FromInt(Record.escapes)}};
	r = 0;
	for (const auto& [Label, Value] : Lines)
	{
		const double Y = kLinesY + 60.0 + kLineStep * r++;
		C.Text(Label, Font(18), FVector2D(X, Y), kLight, kLeft);
		C.Text(Value, Font(18), FVector2D(X + kHalf, Y), kWhite, kRight);
	}
}

void USDProfileSheet::DrawFighters(const FSDHudCanvas& C) const
{
	Head(C, kX, kFightersY, kWide, TEXT("WINS BY FIGHTER"));
	constexpr double kPicture = 76.0;
	const double Step = (kWide - kPicture) / FMath::Max(1, Fighters.Num() - 1);
	for (int32 i = 0; i < Fighters.Num(); ++i)
	{
		const Score S = Record.with(TCHAR_TO_UTF8(*Fighters[i].Id));
		const FVector2D At(kX + i * Step, kFightersY + 44.0);
		const float Seen = S.fights ? 1.f : 0.3f;   // (never played: fainter)
		C.Image(Faces[i], At, FVector2D(kPicture), FLinearColor(Seen, Seen, Seen), 1);
		Bar(C, At.X, At.Y + kPicture + 5.0, kPicture, S, Grown(0.05f * i));
		C.Text(S.fights ? FString::Printf(TEXT("%d of %d"), S.wins, S.fights) : FString(TEXT("-")), Font(16), At + FVector2D(kPicture / 2, kPicture + 26.0), S.fights ? kWhite : kDim, kMiddle);
	}
}

void USDProfileSheet::DrawLast(const FSDHudCanvas& C) const
{
	Head(C, kX, kLastY, kWide, TEXT("LAST MATCHES"));
	const double Y = kLastY + 44.0;
	if (Record.last.empty())
	{
		C.Text(TEXT("Your next matches are listed here."), Font(18, false), FVector2D(kX, Y + 26.0), kGrey, kLeft);
		return;
	}
	constexpr double kSmall = 38.0, kPair = 2 * kSmall + 2.0;
	const double Step = (kWide - kPair) / double(sd::story::PlayerRecord::kLast - 1);
	for (size_t i = 0; i < Record.last.size(); ++i)
	{
		const PastMatch& M = Record.last[i];
		const double X = kX + i * Step;
		const int32 Who[2] = {IndexOf(M.fighter), IndexOf(M.foe)};
		for (int32 k = 0; k < 2; ++k)
		{
			// (the one who lost is darker)
			const float Seen = (k == 0) == M.won ? 1.f : 0.3f;
			const FVector2D At(X + k * (kSmall + 2.0), Y);
			if (Faces.IsValidIndex(Who[k])) C.Image(Faces[Who[k]], At, FVector2D(kSmall), FLinearColor(Seen, Seen, Seen), 1);
			else C.Box(At, FVector2D(kSmall), kTrack, 1);
		}
		C.Box(FVector2D(X, Y + kSmall + 5.0), FVector2D(kPair, 3.0), M.won ? kRed : kTrack, 1);
		C.Text(M.won ? TEXT("WON") : TEXT("LOST"), Spaced(13, 60), FVector2D(X + kPair / 2, Y + kSmall + 24.0), M.won ? kWhite : kGrey, kMiddle);
	}
}
