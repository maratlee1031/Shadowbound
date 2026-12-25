#include "SDPadLesson.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "SDControls.h"
#include "SDCoreIncludes.h"
#include "SDFiles.h"
#include "SDPadPicture.h"
#include "SDScreenWidget.h"

namespace
{
	using namespace sd::fight;

	// the pad (FSDPadPicture: the kind the player holds), drawn this wide
	constexpr float kPictureWidth = float(FSDPadPicture::kWidth);
	constexpr float kPictureHeight = float(FSDPadPicture::kHeight);
	constexpr float kPadWidth = 340.f;
	constexpr float kBottom = 18.f;      // from the foot of the screen
	constexpr float kRowAbove = 64.f;    // the name and notation row's middle, above the pad (clear of LT / RT)
	constexpr float kCheerSeconds = 1.f;

	constexpr float kStickTravel = 62.f;   // how far the knob goes from the middle

	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.58f, 0.58f, 0.6f);
	const FLinearColor kDark(0.05f, 0.05f, 0.06f);
	const FLinearColor kRed(0.9f, 0.1f, 0.08f);
	const FLinearColor kStickLit(1.f, 0.55f, 0.1f);

	// (the PlayStation's signs are not in the menu's font)
	FSlateFontInfo NameFont(ESDPadButton Button, int32 Size)
	{
		return SDPadLook::IsFace(Button) ? USDScreenWidget::BodyFont(Size) : USDScreenWidget::MenuFont(Size, true);
	}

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
	ShowPadOf(FSDControls::Get().PadKind(0));
}

void USDPadLesson::ShowPadOf(ESDPadKind InKind)
{
	Kind = InKind;
	PadPicture = FImageUtils::ImportFileAsTexture2D(FSDFiles::At(FSDPadPicture::Of(Kind).File));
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

void USDPadLesson::SetCourse(int32 Step, int32 Steps, const FString& Why, int32 InTimesDone, int32 InTimes)
{
	CourseStep = Step;
	CourseSteps = Steps;
	CourseWhy = Why;
	TimesDone = InTimesDone;
	Times = InTimes;
}

void USDPadLesson::EndCourse()
{
	bCourseOver = true;
}

void USDPadLesson::DrawCourse(const FSDHudCanvas& Canvas) const
{
	const float Middle = float(Canvas.Size().X) / 2.f;
	constexpr float Top = 142.f;
	constexpr float Width = 1000.f;
	Canvas.Box(FVector2D(Middle - Width / 2.f, Top), FVector2D(Width, bCourseOver ? 176.f : 196.f), FLinearColor(0.02f, 0.02f, 0.025f, 0.78f));
	Canvas.Box(FVector2D(Middle - Width / 2.f, Top), FVector2D(Width, 3.f), kRed);
	const FVector2D Centred(0.5f, 0.5f);
	if (bCourseOver)
	{
		Canvas.Text(TEXT("YOU ARE READY"), USDScreenWidget::MenuFont(46, true, 80), FVector2D(Middle, Top + 48.f), kWhite, Centred);
		Canvas.Text(TEXT("There is more under Learn: Combo Trainer shows every move of every fighter"), USDScreenWidget::MenuFont(20), FVector2D(Middle, Top + 96.f), kGrey, Centred);
		Canvas.Text(USDScreenWidget::WithButtons(TEXT("{A}   Fight the CPU               {B}   Main menu")), USDScreenWidget::MenuFont(22, true), FVector2D(Middle, Top + 140.f), kWhite, Centred);
		return;
	}
	Canvas.Text(FString::Printf(TEXT("HOW TO PLAY     %d / %d"), CourseStep, CourseSteps), USDScreenWidget::MenuFont(16, true, 160), FVector2D(Middle, Top + 24.f), kGrey, Centred);
	Canvas.Text(Title, USDScreenWidget::MenuFont(42, true, 40), FVector2D(Middle, Top + 66.f), kWhite, Centred);
	Canvas.Text(CourseWhy, USDScreenWidget::MenuFont(21), FVector2D(Middle, Top + 110.f), FLinearColor(0.82f, 0.82f, 0.84f), Centred);
	// how often it has been done of how often it has to be
	constexpr float Pip = 14.f;
	constexpr float PipStep = 26.f;
	for (int32 i = 0; i < Times; ++i)
	{
		const float X = Middle + (float(i) - 0.5f * float(Times - 1)) * PipStep;
		Canvas.Circle(FVector2D(X, Top + 136.f), Pip, i < TimesDone ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.25f), 1);
	}
	DrawSkips(Canvas, FVector2D(Middle, Top + 170.f));
}

void USDPadLesson::DrawSkips(const FSDHudCanvas& Canvas, const FVector2D& Middle) const
{
	const FSlateFontInfo Words = USDScreenWidget::MenuFont(17, true);
	// (the Xbox pad has a sign on it and no name: two windows)
	const bool bSign = !bKeys && Kind == ESDPadKind::Xbox;
	const FString Name = bKeys ? FString(TEXT("Tab")) : bSign ? FString(TEXT("\xE7C4")) : SDPadLook::NameOf(ESDPadButton::View, Kind);
	const FSlateFontInfo NameLook = bSign ? USDScreenWidget::IconFont(15) : Words;
	const float Cap = FMath::Max(46.f, float(FSDHudCanvas::Measure(Name, NameLook).X) + 24.f);
	constexpr float High = 30.f, Gap = 10.f, Between = 70.f;
	struct FSkip { const TCHAR* Before; const TCHAR* After; float Filled; };
	const FSkip Skips[] = {{TEXT("Press"), TEXT("Skip this step"), 0.f}, {TEXT("Hold"), TEXT("Skip the whole tutorial"), Skipping}};
	float Width = Between;
	for (const FSkip& S : Skips)
	{
		Width += float(FSDHudCanvas::Measure(S.Before, Words).X + FSDHudCanvas::Measure(S.After, Words).X) + Cap + 2.f * Gap;
	}
	float X = float(Middle.X) - Width / 2.f;
	for (const FSkip& S : Skips)
	{
		Canvas.Text(S.Before, Words, FVector2D(X, Middle.Y), kGrey, FVector2D(0.f, 0.5f));
		X += float(FSDHudCanvas::Measure(S.Before, Words).X) + Gap;
		Canvas.Box(FVector2D(X, Middle.Y - High / 2.f), FVector2D(Cap, High), kWhite, 1);
		if (S.Filled > 0.f)
		{
			Canvas.Box(FVector2D(X, Middle.Y - High / 2.f), FVector2D(Cap * S.Filled, High), kRed, 2);
		}
		Canvas.Text(Name, NameLook, FVector2D(X + Cap / 2.f, Middle.Y), kDark, FVector2D(0.5f, 0.5f));
		X += Cap + Gap;
		Canvas.Text(S.After, Words, FVector2D(X, Middle.Y), kWhite, FVector2D(0.f, 0.5f));
		X += float(FSDHudCanvas::Measure(S.After, Words).X) + Between;
	}
}

void USDPadLesson::Cheer(int32 Count)
{
	Done = Count;
	CheerLeft = kCheerSeconds;
}

void USDPadLesson::Advance(float DeltaSeconds)
{
	CheerLeft = FMath::Max(0.f, CheerLeft - DeltaSeconds);
	bKeys = FSDControls::Get().OnKeyboard(0);
	if (!bKeys && FSDControls::Get().PadKind(0) != Kind)
	{
		ShowPadOf(FSDControls::Get().PadKind(0));   // (another pad was picked up)
	}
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
	if (CourseStep > 0)
	{
		DrawCourse(Canvas);
		if (bCourseOver)
		{
			return;
		}
	}
	const FVector2D Size = Canvas.Size();
	const float Scale = kPadWidth / kPictureWidth;
	const float PadHeight = kPictureHeight * Scale;
	const float Left = float(Size.X) / 2.f - kPadWidth / 2.f;
	const float Top = float(Size.Y) - kBottom - PadHeight;
	if (bKeys)
	{
		DrawKeys(Canvas, float(Size.X) / 2.f, float(Size.Y) - kBottom);
	}
	else
	{
		DrawPad(Canvas, Left, Top, Scale);
	}
	const float RowY = bKeys ? float(Size.Y) - kBottom - 200.f : Top - kRowAbove;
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
	// each action's button, by its name on this pad, lit while it is held
	const FSDPadPicture& Picture = FSDPadPicture::Of(Kind);
	for (int32 a = 0; a < kSDPadActions; ++a)
	{
		const ESDPadButton Button = FSDBindings::Get().Pad(ESDAction(a));
		const bool bLit = (Now.Buttons & FSDBindings::BitOf(ESDAction(a))) != 0;
		const FString Name = SDPadLook::NameOf(Button, Kind);
		const FVector2D Spot = At(Picture.At(Button));
		const FLinearColor Colour = SDPadLook::ColourOf(Button, Kind);
		if (SDPadLook::IsFace(Button))
		{
			if (bLit) Canvas.Circle(Spot, 170.f * Scale, Faded(Colour, 0.35f), 1);
			Canvas.Circle(Spot, 100.f * Scale, bLit ? Colour : FLinearColor(0.06f, 0.06f, 0.07f), 2);
			Canvas.Text(Name, NameFont(Button, 15), Spot, bLit ? kDark : Colour, FVector2D(0.5f, 0.5f));
			continue;
		}
		const FVector2D CapSize(54.f, 28.f);
		Canvas.Box(Spot - CapSize / 2.f, CapSize, bLit ? kWhite : FLinearColor(0.08f, 0.08f, 0.09f, 0.75f), 1);
		Canvas.Text(Name, USDScreenWidget::MenuFont(15, true), Spot, bLit ? kDark : kGrey, FVector2D(0.5f, 0.5f));
	}
	// the left stick: its knob pushed the way the move wants, lit while it is
	const bool bPushed = Now.StickX != 0 || Now.StickY != 0;
	const FVector2D Knob2D = At(FSDPadPicture::Of(Kind).LeftStick + Knob * kStickTravel);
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

void USDPadLesson::DrawKeys(const FSDHudCanvas& Canvas, float CentreX, float Foot) const
{
	constexpr float Cap = 46.f, Gap = 6.f, Name = 18.f, Column = 82.f;
	const FSDControls& Controls = FSDControls::Get();
	auto Key = [&](ESDAction Action, const FVector2D& Middle, bool bLit)
	{
		const FString Label = Controls.Label(0, Action);
		const FVector2D Size(FMath::Max(Cap, float(FSDHudCanvas::Measure(Label, USDScreenWidget::MenuFont(17, true)).X) + 16.f), Cap);
		Canvas.Box(Middle - Size / 2.f, Size, bLit ? kStickLit : FLinearColor(0.05f, 0.05f, 0.06f, 0.85f), 1);
		Canvas.Text(Label, USDScreenWidget::MenuFont(17, true), Middle, bLit ? kDark : kWhite, FVector2D(0.5f, 0.5f));
	};
	Canvas.Box(FVector2D(CentreX - 300.f, Foot - 158.f), FVector2D(600.f, 158.f), FLinearColor(0.02f, 0.02f, 0.025f, 0.6f));
	// walking, jumping and crouching, as they lie on the keyboard
	const FVector2D Down(CentreX - 200.f, Foot - 52.f);
	Key(ESDAction::Up, Down - FVector2D(0.f, Cap + Gap), Now.StickY > 0);
	Key(ESDAction::Down, Down, Now.StickY < 0);
	Key(ESDAction::Left, Down - FVector2D(Cap + Gap, 0.f), Now.StickX < 0);
	Key(ESDAction::Right, Down + FVector2D(Cap + Gap, 0.f), Now.StickX > 0);
	// the rest, each with what it does under it
	struct FPlace { ESDAction Action; const TCHAR* Does; int32 Column, Row; };
	static const FPlace Places[] = {
		{ESDAction::FrontPunch, TEXT("PUNCH"), 0, 0}, {ESDAction::BackPunch, TEXT("PUNCH"), 1, 0}, {ESDAction::Block, TEXT("BLOCK"), 2, 0}, {ESDAction::Boost, TEXT("BOOST"), 3, 0},
		{ESDAction::FrontKick, TEXT("KICK"), 0, 1}, {ESDAction::BackKick, TEXT("KICK"), 1, 1}, {ESDAction::Throw, TEXT("THROW"), 2, 1}};
	for (const FPlace& P : Places)
	{
		const FVector2D Middle(CentreX - 20.f + float(P.Column) * Column, Foot - 128.f + float(P.Row) * (Cap + Name + Gap));
		Key(P.Action, Middle, (Now.Buttons & FSDBindings::BitOf(P.Action)) != 0);
		Canvas.Text(P.Does, USDScreenWidget::MenuFont(11, true), Middle + FVector2D(0.f, Cap / 2.f + 9.f), kGrey, FVector2D(0.5f, 0.5f));
	}
}

void USDPadLesson::DrawRow(const FSDHudCanvas& Canvas, float CentreX, float Y) const
{
	const FSlateFontInfo TitleFont = USDScreenWidget::MenuFont(28, true);
	constexpr float Gap = 30.f;
	constexpr float PartGap = 16.f;
	// measure it all first, to centre the row
	float Presses = 0.f;
	for (int32 i = 0; i < Notation.Num(); ++i)
	{
		Presses += DrawPress(Canvas, Notation[i], FVector2D::ZeroVector, 1.f, false) + (i > 0 ? PartGap : 0.f);
	}
	const float TitleWidth = float(FSDHudCanvas::Measure(Title, TitleFont).X);
	const float Width = TitleWidth + Gap + Presses;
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
	// the buttons by their names on what the player holds: a face button as a disc, the others and keys as caps
	for (int32 a = kSDPadActions - 1; a >= 0; --a)
	{
		const ESDAction Action = ESDAction(a);
		if (!(Press.Buttons & FSDBindings::BitOf(Action)))
		{
			continue;
		}
		Join();
		const ESDPadButton Button = FSDBindings::Get().Pad(Action);
		const FString Name = FSDControls::Get().Label(0, Action);
		const bool bDisc = !bKeys && SDPadLook::IsFace(Button);
		const float W = bDisc ? Disc : FMath::Max(Disc, 24.f + float(FSDHudCanvas::Measure(Name, USDScreenWidget::MenuFont(15, true)).X));
		const FVector2D Middle = At + FVector2D(X + W / 2.f, 0.f);
		if (bDraw && bDisc)
		{
			Canvas.Circle(Middle, Disc, Faded(SDPadLook::ColourOf(Button, Kind), Alpha), 1);
			Canvas.Text(Name, NameFont(Button, 17), Middle, Faded(kDark, FMath::Max(Alpha, 0.6f)), FVector2D(0.5f, 0.5f));
		}
		else if (bDraw)
		{
			Canvas.Box(At + FVector2D(X, -15.f), FVector2D(W, 30.f), Faded(kWhite, Alpha), 1);
			Canvas.Text(Name, USDScreenWidget::MenuFont(15, true), Middle, kDark, FVector2D(0.5f, 0.5f));
		}
		X += W;
	}
	return X;
}
