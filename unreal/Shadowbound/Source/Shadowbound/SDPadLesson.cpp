#include "SDPadLesson.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "SDCoreIncludes.h"
#include "SDFiles.h"
#include "SDScreenWidget.h"

namespace
{
	using namespace sd::fight;

	// the pad: data/ui/pad.png (made by tools/make_pad_diagram.py), 1570 x 1180, drawn this wide
	constexpr float kPictureWidth = 1570.f;
	constexpr float kPictureHeight = 1180.f;
	constexpr float kPadWidth = 340.f;
	constexpr float kBottom = 18.f;      // from the foot of the screen
	constexpr float kRowAbove = 64.f;    // the name and notation row's middle, above the pad (clear of LT / RT)
	constexpr float kCheerSeconds = 1.f;

	// where things are on the picture, in its own pixels
	const FVector2D kStick(413.f, 368.f);
	constexpr float kStickTravel = 62.f;   // how far the knob goes from the middle
	struct FFace { uint8 Bit; const TCHAR* Letter; FVector2D At; FLinearColor Colour; };
	const FFace kFaces[] = {
		{kButton1, TEXT("X"), FVector2D(1065.f, 367.f), FLinearColor(0.24f, 0.47f, 0.78f)},
		{kButton2, TEXT("Y"), FVector2D(1168.f, 268.f), FLinearColor(0.84f, 0.69f, 0.24f)},
		{kButton3, TEXT("A"), FVector2D(1168.f, 469.f), FLinearColor(0.37f, 0.67f, 0.31f)},
		{kButton4, TEXT("B"), FVector2D(1272.f, 367.f), FLinearColor(0.78f, 0.24f, 0.22f)},
	};
	struct FShoulder { uint8 Bit; const TCHAR* Name; FVector2D At; };
	const FShoulder kShoulders[] = {
		{kThrow, TEXT("LB"), FVector2D(430.f, 70.f)},
		{kBlock, TEXT("RT"), FVector2D(1270.f, -40.f)},
		{kSuper, TEXT("R3"), FVector2D(970.f, 655.f)},   // (the right stick, clicked)
	};

	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kDark(0.05f, 0.05f, 0.06f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	const FLinearColor kStickLit(1.f, 0.55f, 0.1f);

	FLinearColor Faded(FLinearColor C, float Alpha)
	{
		C.A *= Alpha;
		return C;
	}

	// an arrow of Segoe Fluent Icons for a direction of the stick (screen terms)
	const TCHAR* Arrow(int32 X, int32 Y)
	{
		if (Y > 0) return TEXT("\xE74A");
		if (Y < 0) return TEXT("\xE74B");
		return X < 0 ? TEXT("\xE72B") : TEXT("\xE72A");
	}
}

void USDPadLesson::NativeConstruct()
{
	Super::NativeConstruct();
	PadPicture = FImageUtils::ImportFileAsTexture2D(FSDFiles::At(TEXT("ui/pad.png")));
	if (PadPicture)
	{
		PadBrush.SetResourceObject(PadPicture);
		PadBrush.ImageSize = FVector2D(kPictureWidth, kPictureHeight);
		PadBrush.DrawAs = ESlateBrushDrawType::Image;
	}
}

void USDPadLesson::SetMove(const FString& InTitle, const TArray<FSDPadPress>& InNotation, const FString& InNote)
{
	Title = InTitle;
	Notation = InNotation;
	Note = InNote;
	Now = FSDPadPress();
	Part = -1;
}

void USDPadLesson::ShowPress(const FSDPadPress& Press, int32 InPart)
{
	Now = Press;
	Part = InPart;
}

void USDPadLesson::Cheer(int32 Count)
{
	Done = Count;
	CheerLeft = kCheerSeconds;
}

void USDPadLesson::Advance(float DeltaSeconds)
{
	CheerLeft = FMath::Max(0.f, CheerLeft - DeltaSeconds);
	FVector2D Target(Now.StickX, -Now.StickY);   // (the picture's y goes down)
	if (!Target.IsNearlyZero())
	{
		Target.Normalize();
	}
	Knob = FMath::Vector2DInterpTo(Knob, Target, DeltaSeconds, 28.f);
}

void USDPadLesson::Draw(const FSDHudCanvas& Canvas) const
{
	if (Notation.Num() == 0)
	{
		return;
	}
	const FVector2D Size = Canvas.Size();
	const float Scale = kPadWidth / kPictureWidth;
	const float PadHeight = kPictureHeight * Scale;
	const float Left = float(Size.X) / 2.f - kPadWidth / 2.f;
	const float Top = float(Size.Y) - kBottom - PadHeight;
	DrawPad(Canvas, Left, Top, Scale);
	const float RowY = Top - kRowAbove;
	DrawRow(Canvas, float(Size.X) / 2.f, RowY);
	if (!Note.IsEmpty())
	{
		Canvas.ShadowText(Note, USDScreenWidget::MenuFont(17), FVector2D(Size.X / 2.f, RowY - 44.f), kGrey, FVector2D(0.5f, 0.5f), 2.f);
	}
	if (CheerLeft > 0.f)
	{
		// the cheer pops in big and fades
		const float T = 1.f - CheerLeft / kCheerSeconds;
		const float Alpha = FMath::Clamp(CheerLeft / (kCheerSeconds * 0.4f), 0.f, 1.f);
		const int32 Big = FMath::RoundToInt(FMath::Lerp(70.f, 58.f, FMath::Min(1.f, T * 4.f)));
		const FString Word = Done > 1 ? FString::Printf(TEXT("NICE  x%d"), Done) : FString(TEXT("NICE"));
		Canvas.StyledText(Word, USDHudPart::Font(Big), FVector2D(Size.X / 2.f, RowY - 100.f), Alpha, FVector2D(0.5f, 0.5f), T, ESDTextFill::Fire);
	}
}

void USDPadLesson::DrawPad(const FSDHudCanvas& Canvas, float Left, float Top, float Scale) const
{
	const FVector2D Origin(Left, Top);
	auto At = [&](const FVector2D& Picture) { return Origin + Picture * Scale; };
	if (PadPicture)
	{
		Canvas.Image(PadBrush, Origin, FVector2D(kPictureWidth, kPictureHeight) * Scale, FLinearColor::White);
	}
	// the face buttons held: the button filled in its colour, a glow round it
	for (const FFace& F : kFaces)
	{
		if (!(Now.Buttons & F.Bit))
		{
			continue;
		}
		Canvas.Circle(At(F.At), 170.f * Scale, Faded(F.Colour, 0.35f), 1);
		Canvas.Circle(At(F.At), 100.f * Scale, F.Colour, 2);
		Canvas.Text(F.Letter, USDScreenWidget::MenuFont(17, true), At(F.At), kDark, FVector2D(0.5f, 0.5f));
	}
	// the shoulder buttons and triggers: a cap each, lit when held
	for (const FShoulder& S : kShoulders)
	{
		const bool bLit = (Now.Buttons & S.Bit) != 0;
		const FVector2D CapSize(54.f, 28.f);
		Canvas.Box(At(S.At) - CapSize / 2.f, CapSize, bLit ? kWhite : FLinearColor(0.08f, 0.08f, 0.09f, 0.75f), 1);
		Canvas.Text(S.Name, USDScreenWidget::MenuFont(15, true), At(S.At), bLit ? kDark : kGrey, FVector2D(0.5f, 0.5f));
	}
	// the left stick: its knob pushed the way the move wants, lit while it is
	const bool bPushed = Now.StickX != 0 || Now.StickY != 0;
	const FVector2D Knob2D = At(kStick + Knob * kStickTravel);
	if (bPushed)
	{
		Canvas.Circle(Knob2D, 190.f * Scale, Faded(kStickLit, 0.3f), 1);
	}
	Canvas.Circle(Knob2D, 120.f * Scale, bPushed ? kStickLit : FLinearColor(0.75f, 0.75f, 0.78f, 0.55f), 2);
	if (bPushed)
	{
		Canvas.Text(Arrow(Now.StickX, Now.StickY), USDScreenWidget::IconFont(14), Knob2D, kDark, FVector2D(0.5f, 0.5f));
	}
}

void USDPadLesson::DrawRow(const FSDHudCanvas& Canvas, float CentreX, float Y) const
{
	const FSlateFontInfo TitleFont = USDScreenWidget::MenuFont(28, true);
	const FSlateFontInfo PaceFont = USDScreenWidget::MenuFont(14, true, 120);
	const FString Pace = bSlow ? TEXT("SLOW") : TEXT("FULL SPEED");
	constexpr float Gap = 30.f;
	constexpr float PartGap = 16.f;
	// measure it all first, to centre the row
	float Presses = 0.f;
	for (int32 i = 0; i < Notation.Num(); ++i)
	{
		Presses += DrawPress(Canvas, Notation[i], FVector2D::ZeroVector, 1.f, false) + (i > 0 ? PartGap : 0.f);
	}
	const float TitleWidth = float(FSDHudCanvas::Measure(Title, TitleFont).X);
	const float PaceWidth = 110.f;
	const float Width = TitleWidth + Gap + Presses + Gap + PaceWidth;
	float X = CentreX - Width / 2.f;
	Canvas.Box(FVector2D(X - 22.f, Y - 30.f), FVector2D(Width + 44.f, 60.f), FLinearColor(0.02f, 0.02f, 0.025f, 0.72f));
	Canvas.Text(Title, TitleFont, FVector2D(X, Y), kWhite, FVector2D(0.f, 0.5f));
	X += TitleWidth + Gap;
	for (int32 i = 0; i < Notation.Num(); ++i)
	{
		X += i > 0 ? PartGap : 0.f;
		const bool bLit = i == Part;
		const float W = DrawPress(Canvas, Notation[i], FVector2D(X, Y), bLit || Part < 0 ? 1.f : 0.4f, true);
		if (bLit)
		{
			Canvas.Box(FVector2D(X, Y + 22.f), FVector2D(W, 3.f), kRed, 3);
		}
		X += W;
	}
	X += Gap;
	Canvas.Text(Pace, PaceFont, FVector2D(X, Y), bSlow ? kGrey : kWhite, FVector2D(0.f, 0.5f));
}

float USDPadLesson::DrawPress(const FSDHudCanvas& Canvas, const FSDPadPress& Press, const FVector2D& At, float Alpha, bool bDraw) const
{
	constexpr float Disc = 34.f;
	constexpr float Plus = 18.f;
	float X = 0.f;
	auto Join = [&]()
	{
		if (X > 0.f)
		{
			if (bDraw)
			{
				Canvas.Text(TEXT("+"), USDScreenWidget::MenuFont(18, true), At + FVector2D(X + Plus / 2.f, 0.f), Faded(kGrey, Alpha), FVector2D(0.5f, 0.5f));
			}
			X += Plus;
		}
	};
	if (Press.StickX != 0 || Press.StickY != 0)
	{
		// the stick: an arrow on a dark square (a diagonal is its two arrows)
		auto One = [&](int32 SX, int32 SY)
		{
			if (bDraw)
			{
				Canvas.Box(At + FVector2D(X, -Disc / 2.f), FVector2D(Disc, Disc), FLinearColor(0.16f, 0.16f, 0.18f, Alpha), 1);
				Canvas.Text(Arrow(SX, SY), USDScreenWidget::IconFont(16), At + FVector2D(X + Disc / 2.f, 0.f), Faded(kStickLit, Alpha), FVector2D(0.5f, 0.5f));
			}
			X += Disc;
		};
		if (Press.StickY != 0)
		{
			One(0, Press.StickY);
		}
		if (Press.StickX != 0)
		{
			if (Press.StickY != 0)
			{
				X += 4.f;
			}
			One(Press.StickX, 0);
		}
	}
	// the shoulders and triggers as caps (LT before RT), then the face buttons as discs
	for (const FShoulder& S : kShoulders)
	{
		if (!(Press.Buttons & S.Bit))
		{
			continue;
		}
		Join();
		const float W = 50.f;
		if (bDraw)
		{
			Canvas.Box(At + FVector2D(X, -14.f), FVector2D(W, 28.f), Faded(kWhite, Alpha), 1);
			Canvas.Text(S.Name, USDScreenWidget::MenuFont(15, true), At + FVector2D(X + W / 2.f, 0.f), kDark, FVector2D(0.5f, 0.5f));
		}
		X += W;
	}
	for (const FFace& F : kFaces)
	{
		if (!(Press.Buttons & F.Bit))
		{
			continue;
		}
		Join();
		if (bDraw)
		{
			Canvas.Circle(At + FVector2D(X + Disc / 2.f, 0.f), Disc, Faded(F.Colour, Alpha), 1);
			Canvas.Text(F.Letter, USDScreenWidget::MenuFont(17, true), At + FVector2D(X + Disc / 2.f, 0.f), Faded(kDark, FMath::Max(Alpha, 0.6f)), FVector2D(0.5f, 0.5f));
		}
		X += Disc;
	}
	return X;
}
