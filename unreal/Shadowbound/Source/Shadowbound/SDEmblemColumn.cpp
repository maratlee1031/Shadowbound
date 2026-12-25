#include "SDEmblemColumn.h"
#include "SDFiles.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

namespace
{
	const FLinearColor kSideColor[2] = {FLinearColor(0.9f, 0.1f, 0.08f), FLinearColor(0.2f, 0.45f, 1.f)};
	const FLinearColor kBoth(0.7f, 0.3f, 0.9f);
	constexpr float kFrame = 4.f;          // the cursor's outline
	constexpr float kSwell = 0.07f;        // how much a tile under a cursor grows
	constexpr float kSweepEvery = 3.4f;    // seconds between bands of light
	constexpr float kSweepTime = 0.6f;     // how long one takes to cross a tile
	constexpr float kSweepWave = 0.09f;    // its delay from one tile to the next (down and across)
	constexpr float kBurstTime = 1.2f;
	constexpr int32 kSparkles = 14;

	// a fixed number from 0 to 1 for a sparkle (each flies its own way, the same each time)
	float Spread(int32 Index, int32 Salt)
	{
		return FMath::Frac(FMath::Abs(FMath::Sin(Index * 12.9898f + Salt * 78.233f) * 43758.547f));
	}

	FLinearColor WithAlpha(FLinearColor Color, float Alpha)
	{
		Color.A = Alpha;
		return Color;
	}
}

void USDEmblemColumn::Init(const TArray<FString>& IconNames, int32 InColumns, float InTile, float InGap)
{
	Columns = FMath::Max(1, InColumns);
	Tile = InTile;
	Gap = InGap;
	Textures.Reset();
	Icons.Reset();
	bEmpty.Reset();
	for (const FString& Name : IconNames)
	{
		const FString Shown = Name.IsEmpty() ? FString(TEXT("random")) : Name;
		Icons.Add(LoadBrush(Shown));
		bEmpty.Add(Name.IsEmpty());
	}
	Blank = LoadBrush(TEXT("blank"));
	Glow = LoadBrush(TEXT("glow"));
	Sweep = LoadBrush(TEXT("sweep"));
	Sparkle = LoadBrush(TEXT("sparkle"));
}

UTexture2D* USDEmblemColumn::PictureOf(const FString& Name)
{
	const FString File = FSDFiles::At(TEXT("ui/emblems") / (Name + TEXT(".png")));
	return FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
}

FSlateBrush USDEmblemColumn::LoadBrush(const FString& Name)
{
	FSlateBrush Brush;
	if (UTexture2D* Picture = PictureOf(Name))
	{
		Textures.Add(Picture);
		Brush.SetResourceObject(Picture);
		Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
		Brush.DrawAs = ESlateBrushDrawType::Image;
	}
	return Brush;
}

FVector2D USDEmblemColumn::GetFullSize() const
{
	const int32 Rows = FMath::DivideAndRoundUp(FMath::Max(1, Icons.Num()), Columns);
	return FVector2D(Columns * Tile + (Columns - 1) * Gap + 2 * Margin, Rows * Tile + (Rows - 1) * Gap + 2 * Margin);
}

FVector2D USDEmblemColumn::CentreOf(int32 Index) const
{
	return FVector2D(Margin + Tile / 2 + (Index % Columns) * (Tile + Gap), Margin + Tile / 2 + (Index / Columns) * (Tile + Gap));
}

void USDEmblemColumn::ShowCursors(int32 Left, int32 Right)
{
	Cursor[0] = Left;
	Cursor[1] = Right;
}

void USDEmblemColumn::ShowLocked(int32 Side, bool bInLocked)
{
	if (bInLocked && !bLocked[Side] && Icons.IsValidIndex(Cursor[Side]))
	{
		BurstTile[Side] = Cursor[Side];
		BurstAge[Side] = 0.f;
	}
	bLocked[Side] = bInLocked;
}

void USDEmblemColumn::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	for (float& Age : BurstAge)
	{
		if (Age >= 0.f)
		{
			Age += DeltaSeconds;
			Age = Age > kBurstTime ? -1.f : Age;
		}
	}
}

void USDEmblemColumn::Draw(const FSDHudCanvas& Canvas) const
{
	for (int32 i = 0; i < Icons.Num(); ++i)
	{
		DrawTile(Canvas, i);
	}
	for (int32 s = 0; s < 2; ++s)
	{
		DrawBurst(Canvas, s);
	}
}

void USDEmblemColumn::DrawTile(const FSDHudCanvas& Canvas, int32 Index) const
{
	const FVector2D C = CentreOf(Index);
	const bool bOn0 = Cursor[0] == Index;
	const bool bOn1 = Cursor[1] == Index;
	const bool bOn = bOn0 || bOn1;
	const bool bChosen = (bOn0 && bLocked[0]) || (bOn1 && bLocked[1]);
	const FLinearColor Colour = bOn0 && bOn1 ? kBoth : bOn0 ? kSideColor[0] : kSideColor[1];
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 4.2f);   // 0..1, a little under once a second

	if (bOn && Has(Glow))
	{
		// a light round it in the cursor's colour, breathing (steady and stronger once chosen)
		const float G = Tile * (bChosen ? 2.3f : 1.9f + 0.15f * Pulse);
		Canvas.Image(Glow, C - FVector2D(G / 2), FVector2D(G), WithAlpha(Colour, bChosen ? 0.75f : 0.4f + 0.25f * Pulse));
	}
	// under a cursor a tile stands out: bigger, at its full light, with an edge in the cursor's colour, brightening and dimming
	const float S = Tile * (bOn ? 1.f + kSwell + (bChosen ? 0.03f : 0.01f * Pulse) : 1.f);
	if (bOn && Has(Blank))
	{
		const float E = S + 2 * kFrame;
		Canvas.Image(Blank, C - FVector2D(E / 2), FVector2D(E), FMath::Lerp(Colour, FLinearColor::White, bChosen ? 0.45f : 0.25f * Pulse), 1);
	}
	if (Has(Icons[Index]))
	{
		const float V = bEmpty[Index] ? 0.2f : bOn ? 1.f : 0.6f;
		Canvas.Image(Icons[Index], C - FVector2D(S / 2), FVector2D(S), FLinearColor(V, V, V, 1.f), bOn ? 4 : 3);
	}
	DrawSweep(Canvas, Index, bEmpty[Index] ? 0.12f : bOn ? 0.55f : 0.3f);
}

void USDEmblemColumn::DrawSweep(const FSDHudCanvas& Canvas, int32 Index, float Strength) const
{
	const float Delay = (Index / Columns + Index % Columns) * kSweepWave;
	const float U = FMath::Fmod(Time - Delay + kSweepEvery, kSweepEvery) / kSweepTime;
	if (U >= 1.f || !Has(Sweep))
	{
		return;
	}
	const FVector2D TopLeft = CentreOf(Index) - FVector2D(Tile / 2) + Canvas.Shift;   // (inside the gold edge)
	const float In = 0.06f * Tile;
	auto OnScreen = [&Canvas](const FVector2D& Local)
	{
		const FVector2D At = Canvas.Geometry.LocalToAbsolute(Local);
		return FVector2f(float(At.X), float(At.Y));
	};
	Canvas.Out.PushClip(FSlateClippingZone(OnScreen(TopLeft + FVector2D(In)), OnScreen(TopLeft + FVector2D(Tile - In, In)),
		OnScreen(TopLeft + FVector2D(In, Tile - In)), OnScreen(TopLeft + FVector2D(Tile - In))));
	// the band's picture slides across, from left of the tile to right of it
	Canvas.Image(Sweep, TopLeft - Canvas.Shift + FVector2D(FMath::Lerp(-Tile, Tile, U), 0.0), FVector2D(Tile), WithAlpha(FLinearColor::White, Strength), 5);
	Canvas.Out.PopClip();
}

void USDEmblemColumn::DrawBurst(const FSDHudCanvas& Canvas, int32 Side) const
{
	const float Age = BurstAge[Side];
	if (Age < 0.f || !Icons.IsValidIndex(BurstTile[Side]))
	{
		return;
	}
	const FVector2D C = CentreOf(BurstTile[Side]);
	const FLinearColor Colour = kSideColor[Side];
	// a white flash over the tile
	if (Age < 0.35f && Has(Blank))
	{
		Canvas.Image(Blank, C - FVector2D(Tile / 2), FVector2D(Tile), WithAlpha(FLinearColor::White, 0.85f * FMath::Square(1.f - Age / 0.35f)), 6);
	}
	// a ring of light spreading out, white turning to the side's colour
	if (Age < 0.6f && Has(Glow))
	{
		const float U = Age / 0.6f;
		const float R = Tile * (1.f + 2.2f * U);
		Canvas.Image(Glow, C - FVector2D(R / 2), FVector2D(R), WithAlpha(FMath::Lerp(FLinearColor::White, Colour, U), 0.9f * (1.f - U)), 6);
	}
	// sparkles flying out all round, slowing down, shrinking and fading
	if (!Has(Sparkle))
	{
		return;
	}
	for (int32 k = 0; k < kSparkles; ++k)
	{
		const float Life = 0.55f + 0.35f * Spread(k, 1);
		if (Age >= Life)
		{
			continue;
		}
		const float U = Age / Life;
		const float Angle = 2.f * PI * (k + 0.5f * Spread(k, 2)) / kSparkles;
		const float Reach = (130.f + 110.f * Spread(k, 3)) * (1.f - FMath::Square(1.f - U));
		const FVector2D At = C + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (Tile * 0.3f + Reach);
		const float Size = (18.f + 14.f * Spread(k, 4)) * (1.f - 0.6f * U);
		Canvas.Image(Sparkle, At - FVector2D(Size / 2), FVector2D(Size), WithAlpha(FMath::Lerp(FLinearColor::White, Colour, 0.8f * U), 1.f - U * U), 7);
	}
}
