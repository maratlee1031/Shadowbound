#include "SDAnnouncer.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float kFadeIn = 0.35f;   // seconds a word takes to fade in
	constexpr float kFadeOut = 0.4f;   // and to fade away, at the end of its time
	constexpr float kLand = 0.25f;     // FIGHT: seconds it takes to come in, then it goes off
	constexpr float kDrop = 0.16f;     // a letter's seconds to drop into place
	constexpr float kNameIn = 0.8f;    // a fighter's name: seconds it takes to fade in (slowly, behind the face)
	constexpr float kFateIn = 1.8f;    // EXECUTION: seconds it takes to seep up out of the black
	constexpr float kFateSize = 560.f; // ... its size (made smaller if it would not fit across the screen)
	constexpr float kFateWidest = 0.92f;   // ... of the screen's width at most
	// the win plate (Plate), in the 1920 x 1080 frame, as MK1 has it
	constexpr float kPlateW = 656.f;
	constexpr float kPlateH = 150.f;
	constexpr float kPlateY = 0.856f;      // its middle, this far down the screen
	constexpr float kPlateIn = 0.12f;      // seconds it takes to come on
	constexpr int32 kPlateText = 37;       // the words' size (their capitals about 33 pixels tall; MK1's 35)
	constexpr float kPlateTextDown = 0.f;  // the words' middle below the plate's
	constexpr float kPlateRule = 37.f;     // the rule under them, below the plate's middle

	// a fixed scatter in 0..1 for stroke I: the plate's ragged edges are the same every time
	float Scatter(int32 I)
	{
		return FMath::Frac(FMath::Sin(I * 12.9898f + 4.1f) * 43758.5453f);
	}

	float EaseOut(float T)
	{
		return 1.f - FMath::Pow(1.f - FMath::Clamp(T, 0.f, 1.f), 3.f);
	}

	// where the calls sit: a little above the screen's middle
	FVector2D MiddleOf(const FVector2D& Size)
	{
		return FVector2D(Size.X / 2.f, Size.Y * 0.42f);
	}
}

void USDAnnouncer::Say(const FSDAnnouncement& InCall)
{
	Call = InCall;
	Total = Left = FMath::Max(0.1f, Call.Seconds);
	bLanded = false;
	Bits.Reset();
	Jolt = FVector2D::ZeroVector;
	if (Call.Voice.IsEmpty())
	{
		return;
	}
	const FString Package = TEXT("/Game/SD/Sounds/Announcer/") + Call.Voice;
	if (FPackageName::DoesPackageExist(Package))
	{
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Call.Voice)))
		{
			UGameplayStatics::PlaySound2D(this, Sound);
		}
	}
}

void USDAnnouncer::Impact(const FVector2D& Centre)
{
	// sparks flying out to both sides, a little upwards
	for (int32 i = 0; i < 46; ++i)
	{
		FSDAnnounceBit B;
		const float Dir = Random.FRand() < 0.5f ? -1.f : 1.f;
		const float Angle = Random.FRandRange(-0.75f, 0.45f);
		B.At = Centre + FVector2D(Random.FRandRange(-220.f, 220.f), Random.FRandRange(-30.f, 30.f));
		B.Speed = FVector2D(Dir * FMath::Cos(Angle), FMath::Sin(Angle)) * Random.FRandRange(500.f, 1500.f);
		B.Life = Random.FRandRange(0.35f, 0.8f);
		B.Size = Random.FRandRange(3.f, 6.f);
		B.Kind = 0;
		Bits.Add(B);
	}
}

void USDAnnouncer::Advance(float DeltaSeconds)
{
	Time += DeltaSeconds;
	Left = FMath::Max(0.f, Left - DeltaSeconds);
	const float Shown = Total - Left;
	const FVector2D Area = GetCachedGeometry().GetLocalSize();
	const FVector2D Middle = MiddleOf(Area);

	// FIGHT hits: the effects go off, and the call shakes for a moment
	Jolt = FVector2D::ZeroVector;
	if (Call.Style == ESDAnnounceStyle::Fight && Left > 0.f)
	{
		if (!bLanded && Shown >= kLand)
		{
			bLanded = true;
			Impact(Middle);
		}
		const float Shake = bLanded ? 1.f - (Shown - kLand) / 0.4f : 0.f;
		if (Shake > 0.f)
		{
			Jolt = FVector2D(FMath::Sin(Time * 83.f), 0.7f * FMath::Sin(Time * 61.f + 1.f)) * 16.f * Shake * Shake;
		}
	}
	for (int32 i = Bits.Num() - 1; i >= 0; --i)
	{
		FSDAnnounceBit& B = Bits[i];
		B.Age += DeltaSeconds;
		if (B.Kind == 0)
		{
			B.Speed.Y += 1400.f * DeltaSeconds;            // sparks fall
			B.Speed *= 1.f - 1.5f * DeltaSeconds;
		}
		B.At += B.Speed * DeltaSeconds;
		if (B.Age >= B.Life)
		{
			Bits.RemoveAtSwap(i);
		}
	}
}

void USDAnnouncer::DrawRule(const FSDHudCanvas& C, const FVector2D& Centre, float HalfGap, float Reach, float Alpha) const
{
	// in the fire's colours
	const FLinearColor Hot(1.f, 0.55f, 0.1f);
	constexpr int32 kPieces = 16;
	for (int32 s = 0; s < 2; ++s)
	{
		const float Dir = s == 0 ? -1.f : 1.f;
		const float Start = Centre.X + Dir * HalfGap;
		C.Diamond(FVector2D(Start, Centre.Y), 14.f, 14.f, FLinearColor(0.045f, 0.006f, 0.f, 0.9f * Alpha), 2);
		C.Diamond(FVector2D(Start, Centre.Y), 9.f, 9.f, FLinearColor(Hot.R, Hot.G, Hot.B, Alpha), 3);
		for (int32 p = 0; p < kPieces; ++p)
		{
			const float Len = Reach / kPieces;
			const float X0 = Start + Dir * (11.f + p * Len);
			const float Fade = 1.f - float(p) / kPieces;
			const float From = Dir > 0.f ? X0 : X0 - Len;
			C.Box(FVector2D(From, Centre.Y - 2.f), FVector2D(Len + 0.5f, 4.f), FLinearColor(0.f, 0.f, 0.f, 0.6f * Fade * Alpha), 2);
			C.Box(FVector2D(From, Centre.Y - 1.f), FVector2D(Len + 0.5f, 2.f), FLinearColor(Hot.R, Hot.G, Hot.B, Fade * Alpha), 3);
		}
	}
}

void USDAnnouncer::DrawLetters(const FSDHudCanvas& C, const FString& Line, const FSlateFontInfo& LineFont, const FVector2D& Centre,
	float Shown, float Start, float Step, float Alpha, ESDTextFill Fill, const FLinearColor& Glow) const
{
	const FSlateFontInfo Styled = FSDHudCanvas::Styled(LineFont);
	const FVector2D Size = FSDHudCanvas::Measure(Line, Styled);
	const FVector2D TopLeft = Centre - Size / 2.f;
	const int32 N = Line.Len();
	const float Done = Start + (N - 1) * Step + kDrop;
	if (Shown >= Done)
	{
		// all in: the whole word, and the light crosses it (not a blood word: no shine on blood)
		const float Sweep = Fill == ESDTextFill::Blood ? -1.f : (Shown - Done) / 0.6f;
		C.StyledText(Line, LineFont, Centre, Alpha, FVector2D(0.5f, 0.5f), Sweep, Fill, Glow);
		return;
	}
	// the letters already in place as one line, then each one still dropping
	const int32 Settled = FMath::Clamp(FMath::FloorToInt((Shown - Start - kDrop) / Step) + 1, 0, N);
	if (Settled > 0)
	{
		C.StyledText(Line.Left(Settled), LineFont, FVector2D(TopLeft.X, Centre.Y), Alpha, FVector2D(0.f, 0.5f), -1.f, Fill, Glow);
	}
	for (int32 i = Settled; i < N; ++i)
	{
		const float T = (Shown - Start - i * Step) / kDrop;
		if (T <= 0.f)
		{
			break;
		}
		if (Line[i] == TEXT(' '))
		{
			continue;
		}
		const float X = TopLeft.X + FSDHudCanvas::LetterAt(Line, Styled, i);
		const float Drop = -(1.f - EaseOut(T)) * Size.Y * 0.4f;
		C.StyledText(Line.Mid(i, 1), LineFont, FVector2D(X, Centre.Y + Drop), Alpha * FMath::Min(1.f, T * 1.5f), FVector2D(0.f, 0.5f), -1.f, Fill, Glow);
	}
}

float USDAnnouncer::Faded(float Start) const
{
	const float In = FMath::SmoothStep(0.f, 1.f, (Total - Left - Start) / (Call.Style == ESDAnnounceStyle::Fight ? kLand : Call.Style == ESDAnnounceStyle::Name ? kNameIn : kFadeIn));
	const float Out = FMath::Clamp(Left / FMath::Min(kFadeOut, Total * 0.4f), 0.f, 1.f);
	return FMath::Min(In, Out);
}

void USDAnnouncer::Draw(const FSDHudCanvas& C) const
{
	const FVector2D Screen = C.Size();
	// the bits of the effects outlive the call by a moment
	for (const FSDAnnounceBit& B : Bits)
	{
		const float T = B.Age / B.Life;
		// a spark: white hot cooling to orange, with a short trail
		const FLinearColor Hot = FMath::Lerp(FLinearColor(1.f, 0.95f, 0.8f), FLinearColor(1.f, 0.4f, 0.08f), T);
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector2D At = B.At - B.Speed * 0.008f * k;
			C.Circle(At, B.Size * (1.f - 0.2f * k), FLinearColor(Hot.R, Hot.G, Hot.B, (1.f - T) * (1.f - 0.22f * k)), 5);
		}
	}
	if (Left <= 0.f || Call.Big.IsEmpty())
	{
		WordSize = FVector2D::ZeroVector;
		return;
	}
	const float Shown = Total - Left;
	const FVector2D Middle = MiddleOf(Screen);
	constexpr ESDTextFill Fire = ESDTextFill::Fire;
	// a line's capitals: about two thirds of its height
	auto Caps = [](const FVector2D& Size) { return Size.Y * 0.67f; };
	auto Measured = [](const FString& Line, const FSlateFontInfo& F) { return FSDHudCanvas::Measure(Line, FSDHudCanvas::Styled(F)); };
	// the light crossing a word once it is in, Start seconds in
	auto SweepFrom = [&](float Start) { return (Shown - Start - kFadeIn - 0.05f) / 0.55f; };

	switch (Call.Style)
	{
	case ESDAnnounceStyle::Round:
	{
		// a small word, spread wide and closing up, over a huge one
		const float BigSize = Call.Big.Len() <= 2 ? 285.f : 195.f;
		const FVector2D Big = Measured(Call.Big, BigFont(int32(BigSize)));
		FSlateFontInfo SmallFont = BigFont(90);
		SmallFont.LetterSpacing = int32(FMath::Lerp(600.f, 220.f, EaseOut(Shown / 0.5f)));
		const FVector2D Small = Measured(Call.Small, SmallFont);
		const float Gap = 14.f;
		const float Top = Middle.Y - (Caps(Big) + Gap + Caps(Small)) / 2.f;
		const FVector2D SmallAt(Middle.X, Top + Caps(Small) / 2.f);
		const FVector2D BigAt(Middle.X, Top + Caps(Small) + Gap + Caps(Big) / 2.f);
		C.StyledText(Call.Big, BigFont(int32(BigSize)), BigAt, Faded(0.1f), FVector2D(0.5f, 0.5f), SweepFrom(0.1f), Fire);
		C.StyledText(Call.Small, SmallFont, SmallAt, Faded(0.f), FVector2D(0.5f, 0.5f), -1.f, Fire);
		DrawRule(C, SmallAt, Small.X / 2.f + 18.f, 150.f * EaseOut(Shown / 0.4f), Faded(0.f));
		WordAt = BigAt;
		WordSize = FVector2D(Big.X, Caps(Big));
		break;
	}
	case ESDAnnounceStyle::Fight:
	{
		// comes in fast, then goes off: a flash, sparks and a shake
		C.StyledText(Call.Big, BigFont(245), Middle, Faded(0.f), FVector2D(0.5f, 0.5f), (Shown - kLand - 0.1f) / 0.4f, Fire);
		const FVector2D Word = Measured(Call.Big, BigFont(245));
		WordAt = Middle;
		WordSize = FVector2D(Word.X, Caps(Word));
		if (Shown >= kLand)
		{
			const float After = Shown - kLand;
			// a warm white flash over the whole screen (a little past its edges, for the shake)
			const float Flash = 1.f - After / 0.25f;
			if (Flash > 0.f)
			{
				C.Box(FVector2D(-40.f, -40.f), Screen + FVector2D(80.f, 80.f), FLinearColor(1.f, 0.9f, 0.75f, 0.55f * Flash * Flash), 7);
			}
		}
		break;
	}
	case ESDAnnounceStyle::Fate:
	{
		// dread, not a bang: huge, dark red, it seeps slowly up out of the black and keeps closing in
		float Size = kFateSize;
		const FVector2D Full = Measured(Call.Big, BigFont(int32(Size)));
		if (Full.X > Screen.X * kFateWidest)
		{
			Size *= Screen.X * kFateWidest / Full.X;
		}
		const float In = FMath::Clamp(Shown / kFateIn, 0.f, 1.f);
		const float Grow = 0.94f + 0.08f * FMath::Clamp(Shown / 5.f, 0.f, 1.f);
		// (in steps of 4 points: every size is a font of its own)
		const FSlateFontInfo WordFont = BigFont(FMath::Max(8, FMath::RoundToInt(Size * Grow / 4.f) * 4));
		const float Fade = 0.8f * FMath::Clamp(Left / kFadeOut, 0.f, 1.f) * In * In;
		C.StyledText(Call.Big, WordFont, Middle, Fade, FVector2D(0.5f, 0.5f), -1.f, ESDTextFill::Blood);
		const FVector2D Word = Measured(Call.Big, BigFont(int32(Size)));
		WordAt = Middle;
		WordSize = FVector2D(Word.X, Caps(Word));
		break;
	}
	case ESDAnnounceStyle::Winner:
	{
		// the name big, WINS spread out under it, then the note between two rules, each fading in in turn
		const FVector2D Name = Measured(Call.Big, BigFont(220));
		FSlateFontInfo WinsFont = BigFont(104);
		const float WinsIn = EaseOut((Shown - 0.25f) / 0.5f);
		WinsFont.LetterSpacing = int32(FMath::Lerp(700.f, 260.f, WinsIn));
		const FVector2D Wins = Measured(Call.Small, WinsFont);
		const float Gap = 12.f;
		const FVector2D NameAt(Middle.X, Middle.Y - (Caps(Wins) + Gap) / 2.f);
		const FVector2D WinsAt(Middle.X, NameAt.Y + Caps(Name) / 2.f + Gap + Caps(Wins) / 2.f);
		C.StyledText(Call.Big, BigFont(220), NameAt, Faded(0.f), FVector2D(0.5f, 0.5f), SweepFrom(0.f), Fire);
		if (!Call.Small.IsEmpty())
		{
			C.StyledText(Call.Small, WinsFont, WinsAt, Faded(0.25f), FVector2D(0.5f, 0.5f), -1.f, Fire);
		}
		if (!Call.Note.IsEmpty())
		{
			const FSlateFontInfo NoteFont = BigFont(62);
			const FVector2D Note = Measured(Call.Note, NoteFont);
			const FVector2D NoteAt(Middle.X, WinsAt.Y + Caps(Wins) / 2.f + 16.f + Caps(Note) / 2.f);
			C.StyledText(Call.Note, NoteFont, NoteAt, Faded(0.55f), FVector2D(0.5f, 0.5f), -1.f, Fire);
			DrawRule(C, NoteAt, Note.X / 2.f + 16.f, 140.f * EaseOut((Shown - 0.55f) / 0.4f), Faded(0.55f));
		}
		WordAt = NameAt;
		WordSize = FVector2D(Name.X, Caps(Name));
		break;
	}
	case ESDAnnounceStyle::Name:
	{
		// huge, in the middle, in blood red; a long name a little smaller, running just off both edges
		constexpr float kSize = 760.f;
		// of the picture's width; two names at once ("A  VS  B", one behind each fighter) stay whole inside it
		const float kWidest = Call.Big.Contains(TEXT(" VS ")) ? 0.92f : 1.06f;
		FSlateFontInfo NameFont = BigFont(int32(kSize));
		FVector2D Word = Measured(Call.Big, NameFont);
		if (Word.X > Screen.X * kWidest)
		{
			NameFont = BigFont(int32(kSize * Screen.X * kWidest / Word.X));
			Word = Measured(Call.Big, NameFont);
		}
		const FVector2D At(Middle.X, Screen.Y * 0.5f);
		C.StyledText(Call.Big, NameFont, At, Faded(0.f), FVector2D(0.5f, 0.5f), -1.f, ESDTextFill::Blood);
		WordAt = At;
		WordSize = FVector2D(Word.X, Caps(Word));
		break;
	}
	case ESDAnnounceStyle::Plate:
	{
		// MK1's: a dark plate painted with a dry brush, low in the middle; the words in a fine serif, pale
		// gold, a copper rule under them turning up at its ends. On at once; it stays (the screen cuts away)
		const float A = FMath::SmoothStep(0.f, 1.f, Shown / kPlateIn);
		const FVector2D Centre(FMath::RoundToFloat(Screen.X / 2.f), FMath::RoundToFloat(Screen.Y * kPlateY));
		const float Left = Centre.X - kPlateW / 2.f;
		const float Top = Centre.Y - kPlateH / 2.f;
		constexpr float kEnd = 16.f;   // the ragged part at each end
		const FLinearColor Ink = Srgb(16, 10, 8, 0.9f * A);
		C.Box(FVector2D(Left + kEnd, Top), FVector2D(kPlateW - 2.f * kEnd, kPlateH), Ink);
		// each end in strokes of the brush, each reaching out its own way, some fainter
		constexpr int32 kStrokes = 25;
		const float Row = kPlateH / kStrokes;
		for (int32 i = 0; i < kStrokes; ++i)
		{
			for (int32 s = 0; s < 2; ++s)
			{
				const float Reach = kEnd * (0.25f + 1.1f * Scatter(i * 2 + s));
				const FLinearColor Stroke = Srgb(16, 10, 8, 0.9f * A * (0.6f + 0.4f * Scatter(i * 2 + s + 100)));
				const float X = s == 0 ? Left + kEnd - Reach : Left + kPlateW - kEnd;
				C.Box(FVector2D(X, Top + i * Row), FVector2D(Reach, Row), Stroke);
			}
		}
		// its long edges a little rough
		constexpr int32 kBits = 14;
		const float Bit = (kPlateW - 2.f * kEnd) / kBits;
		for (int32 i = 0; i < kBits; ++i)
		{
			for (int32 s = 0; s < 2; ++s)
			{
				const float H = 3.f * Scatter(i * 2 + s + 200);
				C.Box(FVector2D(Left + kEnd + i * Bit, s == 0 ? Top - H : Top + kPlateH), FVector2D(Bit, H), Ink);
			}
		}
		// the words
		const FString Line = Call.Small.IsEmpty() ? Call.Big : Call.Big + TEXT(" ") + Call.Small;
		C.Text(Line, PlateFont(kPlateText), FVector2D(Centre.X, Centre.Y + kPlateTextDown), Srgb(236, 204, 150, A), FVector2D(0.5f, 0.5f));
		// the rule under them, its ends bending up
		const FLinearColor Copper = Srgb(181, 101, 58, A);
		const float RuleY = Centre.Y + kPlateRule;
		constexpr float kRuleHalf = 276.f;
		constexpr float kBend = 9.f;
		C.Box(FVector2D(Centre.X - kRuleHalf + kBend, RuleY - 1.f), FVector2D(2.f * (kRuleHalf - kBend), 2.f), Copper, 1);
		for (int32 s = 0; s < 2; ++s)
		{
			const float Dir = s == 0 ? -1.f : 1.f;
			const FVector2D Turn(Centre.X + Dir * (kRuleHalf - kBend), RuleY - kBend);   // the bend's middle
			for (int32 k = 0; k <= 10; ++k)
			{
				const float Th = HALF_PI * k / 10.f;
				C.Box(Turn + FVector2D(Dir * kBend * FMath::Sin(Th), kBend * FMath::Cos(Th)) - FVector2D(1.f, 1.f), FVector2D(2.f, 2.f), Copper, 1);
			}
			C.Box(FVector2D(Turn.X + Dir * kBend - 1.f, Turn.Y - 4.f), FVector2D(2.f, 4.f), Copper, 1);
		}
		WordAt = Centre;
		WordSize = FVector2D(kPlateW, kPlateH);
		break;
	}
	default:
	{
		C.StyledText(Call.Big, BigFont(220), Middle, Faded(0.f), FVector2D(0.5f, 0.5f), SweepFrom(0.f), Fire);
		const FVector2D Word = Measured(Call.Big, BigFont(220));
		WordAt = Middle;
		WordSize = FVector2D(Word.X, Caps(Word));
		break;
	}
	}
}
