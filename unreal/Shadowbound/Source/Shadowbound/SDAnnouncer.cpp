#include "SDAnnouncer.h"
#include "SDLettering.h"
#include "SDPreload.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float kFadeIn = 0.35f;   // seconds a word takes to fade in
	constexpr float kFadeOut = 0.4f;   // and to fade away, at the end of its time
	constexpr float kLand = 0.25f;     // FIGHT: seconds it takes to come in, then it goes off
	constexpr float kNameIn = 0.8f;    // a fighter's name: seconds it takes to fade in (slowly, behind the face)
	constexpr float kFateWidest = 0.92f;   // EXECUTION: of the screen's width at most
	constexpr float kSlam = 0.11f;         // seconds it takes to come down on the picture, from so many times its size
	constexpr float kSlamFrom = 3.2f;
	constexpr float kSlamShake = 0.7f;     // ... and to stop shaking after it
	constexpr int32 kStains = 150;         // the drops it throws out as it lands
	constexpr int32 kRuns = 34;            // the blood running down from its letters
	const FLinearColor kGore(0.2f, 0.f, 0.004f);
	const TCHAR* const kVoices = TEXT("/Game/SD/Sounds/Announcer/");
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

void USDAnnouncer::WantAll(FSDPreload& Preload)
{
	for (const TCHAR* Voice : {TEXT("Round1"), TEXT("Round2"), TEXT("Round3"), TEXT("Fight"), TEXT("Execution"), TEXT("Time"), TEXT("Wins")})
	{
		Preload.Want(FString(kVoices) + Voice);
	}
}

float USDAnnouncer::Heartbeat(float Seconds)
{
	// two thumps close together, then nothing: each comes at once and dies away
	constexpr float kEvery = 1.15f, kSecond = 0.27f;
	const float T = FMath::Fmod(FMath::Max(0.f, Seconds), kEvery);
	const float First = FMath::Exp(-T * 9.f);
	const float Second = T >= kSecond ? 0.7f * FMath::Exp(-(T - kSecond) * 8.f) : 0.f;
	return FMath::Max(First, Second);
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
	const FString Package = kVoices + Call.Voice;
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
	// EXECUTION comes down on it harder still
	if (Call.Style == ESDAnnounceStyle::Fate && Left > 0.f && Shown >= kSlam)
	{
		const float Shake = FMath::Max(0.f, 1.f - (Shown - kSlam) / kSlamShake);
		Jolt = FVector2D(FMath::Sin(Time * 97.f), FMath::Sin(Time * 71.f + 1.f)) * 46.f * Shake * Shake;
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

float USDAnnouncer::Faded(float Start) const
{
	const float In = FMath::SmoothStep(0.f, 1.f, (Total - Left - Start) / (Call.Style == ESDAnnounceStyle::Fight ? kLand : Call.Style == ESDAnnounceStyle::Name ? kNameIn : kFadeIn));
	const float Out = FMath::Clamp(Left / FMath::Min(kFadeOut, Total * 0.4f), 0.f, 1.f);
	return FMath::Min(In, Out);
}

void USDAnnouncer::DrawGore(const FSDHudCanvas& C, const FVector2D& Centre, const FVector2D& Word, float After, float Alpha) const
{
	// the drops: thrown out of the word as it lands, the far ones small and drawn out along their way; they stay
	const float Out = EaseOut(After / 0.22f);
	for (int32 i = 0; i < kStains; ++i)
	{
		const float Turn = 2.f * PI * Scatter(i * 7 + 1);
		const float Far = FMath::Square(Scatter(i * 7 + 2));
		const FVector2D Way(FMath::Cos(Turn), FMath::Sin(Turn));
		const FVector2D From = Centre + FVector2D((Scatter(i * 7 + 3) - 0.5f) * Word.X, (Scatter(i * 7 + 4) - 0.5f) * Word.Y * 0.8f);
		const FVector2D Lands = From + Way * FVector2D(330.f, 240.f) * (0.1f + Far) * Out;
		const float Size = FMath::Lerp(20.f, 4.f, FMath::Sqrt(Far)) * (0.5f + Scatter(i * 7 + 5));
		const FLinearColor Red(kGore.R * (0.7f + 0.8f * Scatter(i * 7 + 6)), 0.f, kGore.B, 0.92f * Alpha);
		for (int32 k = 0; k < 4; ++k)   // (its tail, back the way it came)
		{
			C.Circle(Lands - Way * Size * 0.55f * k * (0.4f + 1.2f * Far), Size * (1.f - 0.22f * k), Red, 1);
		}
	}
	// and what runs down from its letters, each in its own time, slower and slower, a heavy drop at its end
	for (int32 i = 0; i < kRuns; ++i)
	{
		const float T = After - 0.15f - 1.6f * Scatter(i * 5 + 201);
		if (T <= 0.f)
		{
			continue;
		}
		const float X = Centre.X + ((i + 0.2f + 0.6f * Scatter(i * 5 + 202)) / kRuns - 0.5f) * Word.X * 0.98f;
		const float Top = Centre.Y + Word.Y * (0.5f - 0.25f * Scatter(i * 5 + 203));
		const float Long = (90.f + 330.f * Scatter(i * 5 + 204)) * (1.f - FMath::Exp(-T * 0.75f));
		const float Wide = 3.f + 7.f * Scatter(i * 5 + 205);
		const FLinearColor Red(kGore.R * 1.25f, 0.f, kGore.B, 0.95f * Alpha);
		C.Box(FVector2D(X - Wide / 2.f, Top), FVector2D(Wide, Long), Red, 3);
		C.Circle(FVector2D(X, Top + Long), Wide * 1.9f, Red, 3);
		C.Circle(FVector2D(X - Wide * 0.25f, Top + Long - Wide * 0.2f), Wide * 0.5f, FLinearColor(0.8f, 0.12f, 0.1f, 0.5f * Alpha), 4);
	}
}

bool USDAnnouncer::DrawLettered(const FSDHudCanvas& C, const FVector2D& Middle) const
{
	const FSDLettering& Set = FSDLettering::Get();
	const FString Line = Call.Style == ESDAnnounceStyle::Round ? Call.Small + TEXT(" ") + Call.Big : Call.Big;
	if (!Set.Has(Line))
	{
		return false;
	}
	const FVector2D Screen = C.Size();
	const float Shown = Total - Left;
	// made smaller if it would be wider than this share of the screen
	auto Fitted = [&](float Height, float Widest) { return Height * FMath::Min(1.f, Screen.X * Widest / Set.WidthOf(Line, Height)); };
	float Height = 0.f, Alpha = Faded(0.f), Gap = FSDLettering::kGap;
	FVector2D At = Middle;
	FSDLetterColours Colours = FSDLetterColours::Gold();
	switch (Call.Style)
	{
	case ESDAnnounceStyle::Round:
		// MK11's: one small pale line, spread wide and closing up, a thin rule through each side
		Height = 46.f;
		Gap = FMath::Lerp(0.8f, 0.3f, EaseOut(Shown / 0.6f));
		At.Y = Screen.Y * 0.47f;
		Colours = FSDLetterColours::Pale();
		DrawRule(C, At, Set.WidthOf(Line, Height, Gap) / 2.f + 30.f, 260.f * EaseOut(Shown / 0.5f), Alpha);
		break;
	case ESDAnnounceStyle::Fight:
	{
		// comes in fast and a little too big, goes off white hot, then cools to gold
		Height = 320.f * (1.f + 0.25f * (1.f - EaseOut(Shown / kLand)));
		const float Hot = FMath::Clamp(1.f - (Shown - kLand) / 0.45f, 0.f, 1.f);
		Colours.Edge = FMath::Lerp(Colours.Edge, FLinearColor(1.f, 0.95f, 0.75f), Hot);
		Colours.Body = FMath::Lerp(Colours.Body, FLinearColor(1.f, 0.6f, 0.08f, 0.95f), Hot);
		Colours.Glow.A = 0.5f + 0.5f * Hot;
		// a fine line across the whole picture, through the word
		const float Half = (Screen.X / 2.f + 40.f) * EaseOut(Shown / 0.35f);
		const FLinearColor Thread(Colours.Edge.R, Colours.Edge.G, Colours.Edge.B, 0.8f * Alpha);
		C.Box(FVector2D(At.X - Half, At.Y - 1.f), FVector2D(2.f * Half, 2.f), Thread, 0);
		const float Flash = 1.f - (Shown - kLand) / 0.25f;
		if (Shown >= kLand && Flash > 0.f)
		{
			C.Box(FVector2D(-40.f, -40.f), Screen + FVector2D(80.f, 80.f), FLinearColor(1.f, 0.9f, 0.75f, 0.4f * Flash * Flash), 7);
		}
		break;
	}
	case ESDAnnounceStyle::Fate:
	{
		// it comes down on the picture like a blade: white hot, everything shaking, blood thrown out all round it; then
		// it hangs there trembling, a heart beating in it, closing in, the blood running down from its letters
		const float In = FMath::Clamp(Shown / kSlam, 0.f, 1.f);
		const float After = Shown - kSlam;
		const float Beat = After > 0.5f ? Heartbeat(After - 0.5f) : 0.f;
		const float Hot = FMath::Clamp(1.f - After / 0.4f, 0.f, 1.f);
		Height = Fitted(330.f, kFateWidest) * FMath::Lerp(kSlamFrom, 1.f, In * In) * (0.94f + 0.08f * FMath::Clamp(Shown / 5.f, 0.f, 1.f) + 0.035f * Beat);
		Alpha = FMath::Clamp(Left / kFadeOut, 0.f, 1.f) * In;
		Colours = FSDLetterColours::Blood();
		Colours.Edge = FMath::Lerp(Colours.Edge * (1.f + 0.8f * Beat), FLinearColor(1.f, 0.85f, 0.75f), Hot);
		Colours.Body = FMath::Lerp(Colours.Body, FLinearColor(1.f, 0.12f, 0.05f, 1.f), Hot);
		Colours.Edge.A = Colours.Body.A = 1.f;
		Colours.Glow.A = FMath::Clamp(0.45f + 0.55f * FMath::Max(Beat, Hot), 0.f, 1.f);
		const FVector2D Word(Set.WidthOf(Line, Height), Height);
		if (After >= 0.f)
		{
			DrawGore(C, At, Word, After, Alpha);
			// a flash of red over everything, and a fainter one with each beat
			const float Flash = FMath::Square(FMath::Clamp(1.f - After / 0.35f, 0.f, 1.f));
			C.Box(FVector2D(-80.f, -80.f), Screen + FVector2D(160.f, 160.f), FLinearColor(0.9f, 0.02f, 0.01f, Alpha * (0.75f * Flash + 0.07f * Beat)), 0);
			// it trembles: two faint copies of it that never hold still
			for (int32 i = 0; i < 2; ++i)
			{
				const FVector2D Off(FMath::Sin(Time * (43.f + 18.f * i) + i), FMath::Sin(Time * (57.f - 11.f * i)));
				Set.Draw(C, Line, At + Off * (5.f + 12.f * Beat + 40.f * Hot), Height, Colours, Alpha * 0.22f);
			}
		}
		break;
	}
	case ESDAnnounceStyle::Winner:
	{
		// the name big, WINS spread out under it and closing up, then the note between two rules, each in its turn
		Height = Fitted(170.f, 0.8f);
		At.Y -= 45.f;
		const float WinsGap = FMath::Lerp(1.1f, 0.5f, EaseOut((Shown - 0.25f) / 0.5f));
		Set.Draw(C, Call.Small, FVector2D(At.X, At.Y + Height / 2.f + 62.f), 70.f, Colours, Faded(0.25f), WinsGap);
		if (!Call.Note.IsEmpty())
		{
			constexpr float kNote = 34.f, kNoteGap = 0.3f;
			const FVector2D NoteAt(At.X, At.Y + Height / 2.f + 145.f);
			Set.Draw(C, Call.Note, NoteAt, kNote, FSDLetterColours::Pale(), Faded(0.55f), kNoteGap);
			DrawRule(C, NoteAt, Set.WidthOf(Call.Note, kNote, kNoteGap) / 2.f + 26.f, 140.f * EaseOut((Shown - 0.55f) / 0.4f), Faded(0.55f));
		}
		break;
	}
	case ESDAnnounceStyle::Name:
		// huge, behind the face
		Height = Fitted(470.f, 0.94f);
		At.Y = Screen.Y * 0.43f;
		Colours = FSDLetterColours::Blood();
		break;
	default:
		Height = Fitted(200.f, 0.9f);
		break;
	}
	Set.Draw(C, Line, At, Height, Colours, Alpha, Gap);
	WordAt = At;
	WordSize = FVector2D(Set.WidthOf(Line, Height, Gap), Height);
	return true;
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
	if (Call.Style == ESDAnnounceStyle::Plate)
	{
		DrawPlate(C, Shown);
	}
	else if (!DrawLettered(C, MiddleOf(Screen)))   // (a letter the set has not got)
	{
		C.StyledText(Call.Big, Font(150), MiddleOf(Screen), Faded(0.f), FVector2D(0.5f, 0.5f), -1.f, ESDTextFill::Fire);
	}
}

void USDAnnouncer::DrawPlate(const FSDHudCanvas& C, float Shown) const
{
	const FVector2D Screen = C.Size();
	// MK1's: a dark plate painted with a dry brush, low in the middle; the words narrow and spaced, pale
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
	FSlateFontInfo LineFont = Font(kPlateText);
	LineFont.LetterSpacing = 160;
	C.Text(Line, LineFont, FVector2D(Centre.X, Centre.Y + kPlateTextDown), Srgb(236, 204, 150, A), FVector2D(0.5f, 0.5f));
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
}
