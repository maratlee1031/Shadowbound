#include "SDLivingPicture.h"

#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Math/RandomStream.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

namespace
{
	const FVector2f kSheet(1920.f, 1080.f);   // the units everything here is counted in

	// how much of these spots a point has
	float Under(const TArray<FSDSoftSpot>& Spots, const FVector2f& P)
	{
		float Sum = 0.f;
		for (const FSDSoftSpot& S : Spots)
		{
			const FVector2f D = (P - S.At) / S.Half;
			Sum += S.Much * FMath::Exp(-1.4f * D.SizeSquared());
		}
		return Sum;
	}

	// how far a point is pushed. Only sines of the time: it comes round by itself and never jumps
	FVector2f Push(const FVector3f& Weight, const FVector2f& P, float T)
	{
		const float Phase = P.X * 0.0055f + P.Y * 0.0085f;
		const float Breath = 0.5f - 0.5f * FMath::Cos(T * 1.65f);
		return FVector2f(
			Weight.X * (8.5f * FMath::Sin(1.45f * T - Phase) + 3.5f * FMath::Sin(2.55f * T - 1.7f * Phase)) + Weight.Z * 5.f * FMath::Sin(0.55f * T + P.Y * 0.009f),
			Weight.X * 3.2f * FMath::Sin(1.9f * T - 1.3f * Phase) - Weight.Y * 5.5f * Breath + Weight.Z * 2.f * FMath::Sin(0.75f * T + P.X * 0.007f));
	}

	FSlateBrush BrushOf(UTexture2D* Picture)
	{
		FSlateBrush B;
		B.SetResourceObject(Picture);
		B.ImageSize = Picture ? FVector2D(Picture->GetSizeX(), Picture->GetSizeY()) : FVector2D(1.0, 1.0);
		B.DrawAs = ESlateBrushDrawType::Image;
		return B;
	}

	// Four-cornered pieces of one picture, drawn in one go
	struct FPieces
	{
		TArray<FSlateVertex> Points;
		TArray<SlateIndex> Corners;

		// (Middle: where its centre is; Along, Down: from there to its right and its lower edge)
		void Add(const FSlateRenderTransform& To, const FVector2f& Scale, const FVector2f& Middle, const FVector2f& Along, const FVector2f& Down, const FVector2f& FromUV, const FVector2f& ToUV, const FColor& Color)
		{
			const SlateIndex First = SlateIndex(Points.Num());
			Points.Add(FSlateVertex::Make(To, (Middle - Along - Down) * Scale, FromUV, Color));
			Points.Add(FSlateVertex::Make(To, (Middle + Along - Down) * Scale, FVector2f(ToUV.X, FromUV.Y), Color));
			Points.Add(FSlateVertex::Make(To, (Middle + Along + Down) * Scale, ToUV, Color));
			Points.Add(FSlateVertex::Make(To, (Middle - Along + Down) * Scale, FVector2f(FromUV.X, ToUV.Y), Color));
			for (const int32 i : {0, 1, 2, 0, 2, 3})
			{
				Corners.Add(SlateIndex(First + i));
			}
		}

		void Draw(FSlateWindowElementList& Out, int32 Layer, const FSlateBrush& Brush) const
		{
			if (Points.Num() > 0 && Brush.GetResourceObject())
			{
				FSlateDrawElement::MakeCustomVerts(Out, Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(Brush), Points, Corners, nullptr, 0, 0);
			}
		}
	};
}

void SSDLivingPicture::Construct(const FArguments& Args)
{
	ForceVolatile(true);   // (drawn anew each frame)
	SetClipping(EWidgetClipping::ClipToBounds);
}

void SSDLivingPicture::Show(UTexture2D* Picture, UTexture2D* InFog, UTexture2D* Flecks, const FSDPictureMoves& Moves)
{
	Paper = BrushOf(Picture);
	Wash = BrushOf(InFog);
	Drops = BrushOf(Flecks);
	Fog = Moves.Fog;
	bPetals = Moves.bPetals;
	Still = Moves.Still;
	Weights.Reset((kAcross + 1) * (kDown + 1));
	for (int32 y = 0; y <= kDown; ++y)
	{
		for (int32 x = 0; x <= kAcross; ++x)
		{
			const FVector2f P(x / float(kAcross), y / float(kDown));
			const float Free = 1.f - FMath::Clamp(Under(Moves.Still, P) * 1.25f, 0.f, 1.f);
			Weights.Add(FVector3f(FMath::Min(1.2f, Under(Moves.Sway, P)) * Free, FMath::Min(1.f, Under(Moves.Breath, P)), FMath::Min(1.3f, Under(Moves.Mist, P)) * Free));
		}
	}
}

int32 SSDLivingPicture::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	if (!Paper.GetResourceObject() || Weights.IsEmpty())
	{
		return Layer;
	}
	const FSlateRenderTransform To = Geometry.ToPaintGeometry().GetAccumulatedRenderTransform();
	const FVector2f Scale = FVector2f(Geometry.GetLocalSize()) / kSheet;
	const float Seen = Style.GetColorAndOpacityTint().A;
	const auto Ink = [Seen](uint8 R, uint8 G, uint8 B, float Much) { return FColor(R, G, B, uint8(FMath::Clamp(Seen * Much, 0.f, 1.f) * 255.f)); };

	// the picture: each point of the grid stays, what is painted there moves
	FPieces Sheet;
	Sheet.Points.Reserve(Weights.Num());
	Sheet.Corners.Reserve(kAcross * kDown * 6);
	const FColor Whole = Ink(255, 255, 255, 1.f);
	for (int32 y = 0, i = 0; y <= kDown; ++y)
	{
		for (int32 x = 0; x <= kAcross; ++x, ++i)
		{
			const FVector2f P = FVector2f(x / float(kAcross), y / float(kDown)) * kSheet;
			const FVector2f From = (P - Push(Weights[i], P, Time)) / kSheet;
			Sheet.Points.Add(FSlateVertex::Make(To, P * Scale, FVector2f(FMath::Clamp(From.X, 0.f, 1.f), FMath::Clamp(From.Y, 0.f, 1.f)), Whole));
			if (x < kAcross && y < kDown)
			{
				const int32 Row = kAcross + 1;
				for (const int32 n : {i, i + 1, i + Row + 1, i, i + Row + 1, i + Row})
				{
					Sheet.Corners.Add(SlateIndex(n));
				}
			}
		}
	}
	Sheet.Draw(Out, Layer, Paper);

	// two sheets of thin wash that go past each other (the ends of the picture meet)
	FPieces Mist;
	constexpr float kWide = 2600.f;
	const auto AddMist = [&](float Left, float Top, float High, float Much)
	{
		Mist.Add(To, Scale, FVector2f(Left + kWide * 0.5f, Top + High * 0.5f), FVector2f(kWide * 0.5f, 0.f), FVector2f(0.f, High * 0.5f),
			FVector2f::ZeroVector, FVector2f(1.f, 1.f), Ink(255, 255, 255, Much * Fog));
	};
	const float Slow = FMath::Fmod((Time + 3.f) * 26.f, kWide), Back = FMath::Fmod((Time + 3.f) * 17.f, kWide) + 600.f;
	AddMist(-Slow, 430.f, 560.f, 0.30f);
	AddMist(kWide - Slow, 430.f, 560.f, 0.30f);
	AddMist(Back - kWide, 300.f, 640.f, 0.20f);
	AddMist(Back, 300.f, 640.f, 0.20f);
	Mist.Draw(Out, Layer + 1, Wash);

	// drops of ink, or red petals, in the wind
	FPieces Wind;
	FRandomStream Dice(4);
	for (int32 i = 0, Many = bPetals ? 26 : 15; i < Many; ++i)
	{
		const float X0 = Dice.FRand(), Y0 = Dice.FRand(), Speed = Dice.FRand(), Size = Dice.FRand(), Start = Dice.FRand(), Kind = Dice.FRand();
		const float Gone = FMath::Frac(Time / (7.f + 6.f * Speed) + Start);
		const FVector2f At = FVector2f(X0 * 1.5f - 0.1f - Gone * (0.42f + 0.3f * Speed), Y0 * 0.9f - 0.1f + Gone * (0.30f + 0.2f * Kind) + 0.018f * FMath::Sin(Time * 1.3f + Start * 40.f)) * kSheet;
		const float Half = (5.f + 13.f * Size * Size) * (bPetals ? 1.25f : 1.f);
		const float Turn = Time * (0.6f + Speed) * (Kind > 0.5f ? 1.f : -1.f) + Start * 6.f;
		const FVector2f Along(FMath::Cos(Turn) * Half, FMath::Sin(Turn) * Half);
		const bool bRed = Kind < (bPetals ? 0.75f : 0.12f);
		const float Much = FMath::Min3(1.f, Gone * 6.f, (1.f - Gone) * 6.f) * (bPetals ? 0.85f : 0.55f)
			* (1.f - FMath::Clamp(Under(Still, At / kSheet) * 2.5f, 0.f, 1.f));
		const float U = (i % 4) * 0.25f;
		Wind.Add(To, Scale, At, Along, FVector2f(-Along.Y, Along.X), FVector2f(U, 0.f), FVector2f(U + 0.25f, 1.f), bRed ? Ink(150, 18, 16, Much) : Ink(22, 20, 24, Much));
	}
	Wind.Draw(Out, Layer + 2, Drops);
	return Layer + 2;
}

void USDLivingPicture::Show(UTexture2D* InPicture, UTexture2D* InFog, UTexture2D* InFlecks, const FSDPictureMoves& InMoves)
{
	Picture = InPicture;
	Fog = InFog;
	Flecks = InFlecks;
	Moves = InMoves;
	if (Drawn)
	{
		Drawn->Show(Picture, Fog, Flecks, Moves);
	}
}

void USDLivingPicture::SetTime(float Seconds)
{
	if (Drawn)
	{
		Drawn->SetTime(Seconds);
	}
}

TSharedRef<SWidget> USDLivingPicture::RebuildWidget()
{
	Drawn = SNew(SSDLivingPicture);
	Drawn->Show(Picture, Fog, Flecks, Moves);
	return Drawn.ToSharedRef();
}

void USDLivingPicture::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Drawn.Reset();
}
