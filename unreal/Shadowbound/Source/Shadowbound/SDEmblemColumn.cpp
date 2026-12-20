#include "SDEmblemColumn.h"
#include "SDFiles.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

namespace
{
	const FLinearColor kSideColor[2] = {FLinearColor(0.9f, 0.1f, 0.08f), FLinearColor(0.2f, 0.45f, 1.f)};
	const FLinearColor kBoth(0.7f, 0.3f, 0.9f);
	const FLinearColor kSlot(0.012f, 0.012f, 0.014f, 0.92f);   // (linear: near black on screen)
	constexpr float kFrame = 4.f;          // the cursor's outline
	constexpr float kIconShare = 0.74f;    // the icon's size, of the tile's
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
		Icons.Add({LoadBrush(Shown), LoadBrush(Shown + TEXT("_glow"))});
		bEmpty.Add(Name.IsEmpty());
	}
	Glow = LoadBrush(TEXT("glow"));
	Sweep = LoadBrush(TEXT("sweep"));
	Sparkle = LoadBrush(TEXT("sparkle"));
}

FSlateBrush USDEmblemColumn::LoadBrush(const FString& Name)
{
	FSlateBrush Brush;
	const FString File = FSDFiles::At(TEXT("ui/emblems") / (Name + TEXT(".png")));
	if (UTexture2D* Picture = FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr)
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
	const FVector2D Half(Tile / 2, Tile / 2);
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
	if (bOn)
	{
		// its outline, brightening and dimming
		const FLinearColor Edge = FMath::Lerp(Colour, FLinearColor::White, bChosen ? 0.35f : 0.25f * Pulse);
		Canvas.Box(C - Half - FVector2D(kFrame), FVector2D(Tile + 2 * kFrame), Edge, 1);
	}
	// the dark slot, a little lighter at the top, with a fine bright edge along it
	Canvas.Box(C - Half, FVector2D(Tile), kSlot, 2);
	Canvas.Box(C - Half, FVector2D(Tile, Tile / 2), FLinearColor(1.f, 1.f, 1.f, 0.025f), 2);
	Canvas.Box(C - Half, FVector2D(Tile, 2.0), FLinearColor(1.f, 1.f, 1.f, 0.12f), 2);

	const FIcon& Icon = Icons[Index];
	if (Has(Icon.Shape))
	{
		// under a cursor: bigger, swelling with the pulse, its light in the cursor's colour behind it
		const float S = Tile * kIconShare * (bOn ? 1.f + 0.04f * Pulse + (bChosen ? 0.05f : 0.f) : 1.f);
		if (bOn && Has(Icon.Light))
		{
			Canvas.Image(Icon.Light, C - FVector2D(S / 2), FVector2D(S), WithAlpha(Colour, bChosen ? 1.f : 0.7f + 0.3f * Pulse), 3);
		}
		const float V = bEmpty[Index] ? 0.22f : bOn ? 1.f : 0.5f;
		Canvas.Image(Icon.Shape, C - FVector2D(S / 2), FVector2D(S), FLinearColor(V, V, V, 1.f), 4);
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
	const FVector2D TopLeft = CentreOf(Index) - FVector2D(Tile / 2) + Canvas.Shift;
	auto OnScreen = [&Canvas](const FVector2D& Local)
	{
		const FVector2D At = Canvas.Geometry.LocalToAbsolute(Local);
		return FVector2f(float(At.X), float(At.Y));
	};
	Canvas.Out.PushClip(FSlateClippingZone(OnScreen(TopLeft), OnScreen(TopLeft + FVector2D(Tile, 0.0)),
		OnScreen(TopLeft + FVector2D(0.0, Tile)), OnScreen(TopLeft + FVector2D(Tile))));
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
	if (Age < 0.35f)
	{
		Canvas.Box(C - FVector2D(Tile / 2), FVector2D(Tile), WithAlpha(FLinearColor::White, 0.85f * FMath::Square(1.f - Age / 0.35f)), 6);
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
