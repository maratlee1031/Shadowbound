#include "SDVoteBoard.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "SDFiles.h"
#include "SDScreenWidget.h"
#include "SDSounds.h"

namespace
{
	const FLinearColor kSideColor[2] = {FLinearColor(0.9f, 0.1f, 0.08f), FLinearColor(0.2f, 0.45f, 1.f)};
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.6f, 0.6f, 0.62f);
	const FLinearColor kCard(0.018f, 0.018f, 0.02f);
	// in the 1920 x 1080 frame
	constexpr float kCardW = 408.f;
	constexpr float kCardH = 700.f;
	constexpr float kGap = 30.f;
	constexpr float kMiddleY = 540.f;
	constexpr float kTitleY = 96.f;
	constexpr float kFrame = 5.f;
	constexpr float kTag = 38.f;        // the height of a player's tag over its frame
	constexpr float kNameUp = 92.f;     // the card's name, from its foot
	constexpr float kNoteUp = 42.f;
	constexpr int32 kShades = 40;
}

void USDVoteBoard::Open(const FString& InTitle, const TArray<FSDVoteCard>& InCards)
{
	Title = InTitle;
	Cards = InCards;
	Brushes.Reset();
	Pictures.Reset();
	for (const FSDVoteCard& Card : Cards)
	{
		const FString File = FSDFiles::At(TEXT("ui/stages") / (Card.Picture + TEXT(".jpg")));
		UTexture2D* Picture = !Card.Picture.IsEmpty() && FPaths::FileExists(File) ? FImageUtils::ImportFileAsTexture2D(File) : nullptr;
		Pictures.Add(Picture);
		FSlateBrush& Brush = Brushes.AddDefaulted_GetRef();
		if (Picture)
		{
			Brush.SetResourceObject(Picture);
			Brush.ImageSize = FVector2D(Picture->GetSizeX(), Picture->GetSizeY());
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}
	for (int32 s = 0; s < 2; ++s)
	{
		On[s] = 0;
		Glide[s] = -1.f;
		bStanding[s] = false;
		Flash[s] = 0.f;
	}
	Decided = -1;
	Since = Time = 0.f;
}

void USDVoteBoard::SetVote(int32 Of, int32 Card, bool bStands, const FString& Who)
{
	Names[Of] = Who;
	if (On[Of] != Card && Glide[Of] >= 0.f && Decided < 0)
	{
		USDSounds::Menu(this, ESDMenuInput::Right);
	}
	On[Of] = Card;
	if (Glide[Of] < 0.f)
	{
		Glide[Of] = float(Card);
	}
	if (bStands && !bStanding[Of])
	{
		Flash[Of] = 1.f;
		USDSounds::Play(this, TEXT("ui_pick"));
	}
	bStanding[Of] = bStands;
}

void USDVoteBoard::Decide(int32 Card, bool bByLot, const FString& Whose)
{
	if (Decided < 0)
	{
		Decided = Card;
		bLot = bByLot;
		Winner = Whose;
		Since = 0.f;
	}
}

int32 USDVoteBoard::LitNow() const
{
	if (Decided < 0 || !bLot || Since >= kLotFor)
	{
		return Decided;
	}
	// slower and slower; the last jump lands on the one it is
	constexpr int32 kJumps = 11;
	const float U = 1.f - FMath::Square(1.f - Since / kLotFor);
	const int32 Left = kJumps - FMath::Min(kJumps, FMath::FloorToInt(U * (kJumps + 1)));
	return Left % 2 == 0 ? Decided : On[0] == Decided ? On[1] : On[0];
}

void USDVoteBoard::Advance(float DeltaSeconds)
{
	const int32 Was = LitNow();
	Time += DeltaSeconds;
	Since += DeltaSeconds;
	for (int32 s = 0; s < 2; ++s)
	{
		Glide[s] = FMath::FInterpTo(Glide[s], float(On[s]), DeltaSeconds, 16.f);
		Flash[s] = FMath::Max(0.f, Flash[s] - DeltaSeconds * 2.5f);
	}
	if (LitNow() != Was)
	{
		USDSounds::Menu(this, ESDMenuInput::Right);
	}
}

void USDVoteBoard::Draw(const FSDHudCanvas& Canvas) const
{
	if (!Cards.Num())
	{
		return;
	}
	const FVector2D Size = Canvas.Size();
	Canvas.Box(FVector2D::ZeroVector, Size, FLinearColor(0.f, 0.f, 0.f, 0.94f));
	const float Middle = Size.X / 2.f;
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Time / 0.35f, 0.f, 1.f), 3.f);
	const int32 N = Cards.Num();
	const float Left = Middle - (N * kCardW + (N - 1) * kGap) / 2.f;
	const float Top = (Size.Y - 1080.f) / 2.f + kMiddleY - kCardH / 2.f + 30.f;
	const auto CornerOf = [&](float At) { return FVector2D(Left + At * (kCardW + kGap), Top + (1.f - In) * 60.f); };
	const int32 Lit = LitNow();
	const bool bLanded = Decided >= 0 && (!bLot || Since >= kLotFor);
	Canvas.Text(bLanded ? Cards[Decided].Name.ToUpper() : Title, USDScreenWidget::MenuFont(bLanded ? 40 : 30, true, 240), FVector2D(Middle, Top - 128.f), kWhite, FVector2D(0.5, 0.5));
	Canvas.Text(!bLanded ? (Decided >= 0 ? TEXT("TWO VOTES.  ONE IS DRAWN") : TEXT("BOTH OF YOU VOTE")) : bLot ? *FString::Printf(TEXT("%s'S VOTE"), *Winner) : TEXT("BOTH VOTED FOR IT"),
		USDScreenWidget::MenuFont(17, true, 160), FVector2D(Middle, Top - 84.f), kGrey, FVector2D(0.5, 0.5));

	for (int32 i = 0; i < N; ++i)
	{
		const FVector2D At = CornerOf(float(i));
		const FVector2D Card(kCardW, kCardH);
		const bool bOn = Lit >= 0 ? Lit == i : On[0] == i || On[1] == i;
		const float Light = Lit >= 0 ? (bOn ? 1.f : 0.16f) : bOn ? 1.f : 0.38f;
		if (Pictures[i])
		{
			Canvas.Image(Brushes[i], At, Card, FLinearColor(Light, Light, Light, In), 1);
		}
		else
		{
			Canvas.Box(At, Card, FLinearColor(kCard.R * 2.f * Light, kCard.G * 2.f * Light, kCard.B * 2.f * Light, In), 1);
			FSDHudCanvas Over{Canvas.Geometry, Canvas.Out, Canvas.Layer + 2, Canvas.Opacity, Canvas.Shift};
			Over.Text(Cards[i].Big, USDScreenWidget::MenuFont(190, true), At + FVector2D(kCardW / 2.f, kCardH * 0.40f), FLinearColor(Light, Light, Light, In), FVector2D(0.5, 0.5));
		}
		// its foot in the dark, its name there
		for (int32 k = 0; k < kShades; ++k)
		{
			constexpr float Step = 5.f;
			Canvas.Box(At + FVector2D(0.f, kCardH - (k + 1) * Step), FVector2D(kCardW, Step), FLinearColor(0.f, 0.f, 0.f, In * 0.92f * (1.f - float(k) / kShades)), 2);
		}
		FSDHudCanvas Words{Canvas.Geometry, Canvas.Out, Canvas.Layer + 3, Canvas.Opacity, Canvas.Shift};
		const float Ink = FMath::Max(Light, 0.3f);
		Words.Text(Cards[i].Name.ToUpper(), USDScreenWidget::MenuFont(30, true, 140), At + FVector2D(kCardW / 2.f, kCardH - kNameUp), FLinearColor(Ink, Ink, Ink, In), FVector2D(0.5, 0.5));
		Words.Text(Cards[i].Note, USDScreenWidget::MenuFont(16, false, 60), At + FVector2D(kCardW / 2.f, kCardH - kNoteUp), kGrey.CopyWithNewOpacity(In * Ink), FVector2D(0.5, 0.5));
	}

	// each player's frame and tag: both on one card, the right one's lies inside the left one's and its tag beside it
	const bool bShared = On[0] == On[1];
	for (int32 s = 0; s < 2 && Lit < 0; ++s)
	{
		const float Inside = s == 1 && FMath::Abs(Glide[0] - Glide[1]) < 0.4f ? kFrame + 3.f : 0.f;
		const FVector2D At = CornerOf(Glide[s]) + FVector2D(Inside);
		const FVector2D Card(kCardW - 2.f * Inside, kCardH - 2.f * Inside);
		const float Pulse = bStanding[s] ? 1.f : 0.65f + 0.2f * FMath::Sin(Time * 4.f);
		const FLinearColor Colour = FMath::Lerp(kSideColor[s] * Pulse, kWhite, Flash[s]).CopyWithNewOpacity(In);
		Canvas.Box(At, FVector2D(Card.X, kFrame), Colour, 4);
		Canvas.Box(At + FVector2D(0.f, Card.Y - kFrame), FVector2D(Card.X, kFrame), Colour, 4);
		Canvas.Box(At, FVector2D(kFrame, Card.Y), Colour, 4);
		Canvas.Box(At + FVector2D(Card.X - kFrame, 0.f), FVector2D(kFrame, Card.Y), Colour, 4);
		const float Wide = bShared ? kCardW / 2.f : kCardW;
		const FVector2D Tag(CornerOf(Glide[s]).X + (bShared && s == 1 ? kCardW / 2.f : 0.f), CornerOf(0.f).Y - kTag);
		Canvas.Box(Tag, FVector2D(Wide, kTag), bStanding[s] ? Colour : FLinearColor(0.03f, 0.03f, 0.035f, In), 4);
		FSDHudCanvas Words{Canvas.Geometry, Canvas.Out, Canvas.Layer + 5, Canvas.Opacity, Canvas.Shift};
		Words.Text(Names[s], USDScreenWidget::MenuFont(17, true, 80), Tag + FVector2D(Wide / 2.f, kTag / 2.f), (bStanding[s] ? kWhite : kSideColor[s] * 1.3f).CopyWithNewOpacity(In), FVector2D(0.5, 0.5));
	}
	// the one it is
	if (bLanded)
	{
		const float Glow = FMath::Max(0.f, 1.f - (Since - (bLot ? kLotFor : 0.f)) * 2.f);
		const FVector2D At = CornerOf(float(Decided));
		const FLinearColor Edge = kWhite.CopyWithNewOpacity(0.9f);
		Canvas.Box(At, FVector2D(kCardW, kFrame), Edge, 4);
		Canvas.Box(At + FVector2D(0.f, kCardH - kFrame), FVector2D(kCardW, kFrame), Edge, 4);
		Canvas.Box(At, FVector2D(kFrame, kCardH), Edge, 4);
		Canvas.Box(At + FVector2D(kCardW - kFrame, 0.f), FVector2D(kFrame, kCardH), Edge, 4);
		Canvas.Box(At, FVector2D(kCardW, kCardH), FLinearColor(1.f, 1.f, 1.f, 0.25f * Glow), 4);
	}
}
