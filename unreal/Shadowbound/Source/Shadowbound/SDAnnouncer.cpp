#include "SDAnnouncer.h"
#include "SDSounds.h"

#include "SDScreenWidget.h"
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
	constexpr float kNameIn = 0.35f;   // a fighter's name: seconds it takes to slide in ...
	constexpr float kNameEdge = 130.f; // ... this far from its side of the screen ...
	constexpr float kNameY = 0.86f;    // ... standing this far down it
	constexpr int32 kNameText = 60;
	constexpr float kFateWidest = 0.93f;   // EXECUTION fills the screen: this share of its width and of its height
	constexpr float kFateHighest = 0.88f;
	constexpr float kFateGap = 0.043f;     // ... its tall letters close together
	constexpr float kSlam = 0.11f;         // seconds it takes to come down on the picture, from so many times its size
	constexpr float kSlamFrom = 3.2f;
	constexpr float kHeartAfter = 0.5f;    // ... and till a heart begins to beat in it: every so often, two thumps
	constexpr float kHeartEvery = 1.15f;
	constexpr float kHeartSecond = 0.27f;
	constexpr float kSlamShake = 0.7f;     // ... and to stop shaking after it
	constexpr int32 kStains = 150;         // the drops it throws out as it lands
	constexpr int32 kRuns = 34;            // the blood running down from its letters
	const FLinearColor kGore(0.2f, 0.f, 0.004f);
	const TCHAR* const kVoices = TEXT("/Game/SD/Sounds/Announcer/");
	// who won, beside the winner's picture: the middle of its words across the screen, of its width ...
	constexpr float kWinnerAcross = 0.68f;   // (when the winner stands on the left; the right one's are mirrored)
	constexpr float kWinnerWide = 0.52f;     // ... and the name's width at most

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
	// the letters' pictures: read at the first FIGHT they held the game up for four frames
	FSDLettering::Get();
	FSDLettering::Tall();
	for (const TCHAR* Voice : {TEXT("Round1"), TEXT("Round2"), TEXT("Round3"), TEXT("Fight"), TEXT("Execution"), TEXT("Time"), TEXT("Wins")})
	{
		Preload.Want(FString(kVoices) + Voice);
	}
}

float USDAnnouncer::Heartbeat(float Seconds)
{
	// two thumps close together, then nothing: each comes at once and dies away
	const float T = FMath::Fmod(FMath::Max(0.f, Seconds), kHeartEvery);
	const float First = FMath::Exp(-T * 9.f);
	const float Second = T >= kHeartSecond ? 0.7f * FMath::Exp(-(T - kHeartSecond) * 8.f) : 0.f;
	return FMath::Max(First, Second);
}

void USDAnnouncer::Say(const FSDAnnouncement& InCall)
{
	Call = InCall;
	Total = Left = FMath::Max(0.1f, Call.Seconds);
	bLanded = false;
	Beats = -1;
	Bits.Reset();
	Jolt = FVector2D::ZeroVector;
	if (Call.Voice.IsEmpty())
	{
		return;
	}
	const FString Package = kVoices + Call.Voice;
	// the word's own blow: FIGHT and EXECUTION as they hit the picture
	const bool bFight = Call.Style == ESDAnnounceStyle::Fight, bFate = Call.Style == ESDAnnounceStyle::Fate;
	const TCHAR* Struck = bFight ? TEXT("fight") : bFate ? TEXT("execution") : Call.Style == ESDAnnounceStyle::Round ? TEXT("round")
		: Call.Style == ESDAnnounceStyle::Winner ? TEXT("win") : TEXT("time");
	USDSounds::Play(this, Struck, 1.f, 1.f, bFight ? kLand : bFate ? kSlam : 0.f);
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

	// (EXECUTION: the heart beating in it is heard)
	if (Call.Style == ESDAnnounceStyle::Fate && Left > 0.f)
	{
		const int32 Now = FMath::FloorToInt((Shown - kSlam - kHeartAfter) / kHeartEvery);
		if (Now >= 0 && Now != Beats)
		{
			USDSounds::Play(this, TEXT("heart"));
			USDSounds::Play(this, TEXT("heart"), 0.6f, 0.94f, kHeartSecond);
		}
		Beats = Now;
	}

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
		const float Top = Centre.Y + Word.Y * (0.5f - (Word.Y > 500.f ? 0.8f : 0.25f) * Scatter(i * 5 + 203));   // (a tall word: anywhere down it)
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
	const bool bTall = Call.Style == ESDAnnounceStyle::Fate && FSDLettering::Tall().Has(Call.Big);
	const FSDLettering& Set = bTall ? FSDLettering::Tall() : FSDLettering::Get();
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
		// (over the stage, not on black: large, on a dark band that is softest at its edges)
		Height = Call.Note.IsEmpty() ? 46.f : 150.f;
		Gap = FMath::Lerp(0.8f, 0.3f, EaseOut(Shown / 0.6f));
		At.Y = Screen.Y * 0.47f;
		Colours = FSDLetterColours::Pale();
		if (!Call.Note.IsEmpty())
		{
			constexpr int32 kStrips = 48;
			constexpr float kBand = 380.f, kDarkest = 0.8f;
			for (int32 i = 0; i < kStrips; ++i)
			{
				const float Off = (i + 0.5f) / kStrips * 2.f - 1.f;
				C.Box(FVector2D(-40.f, At.Y + (float(i) / kStrips - 0.5f) * kBand), FVector2D(Screen.X + 80.f, kBand / kStrips),
					FLinearColor(0.f, 0.f, 0.f, kDarkest * FMath::Square(1.f - Off * Off) * Alpha), 0);
			}
		}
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
		const float Beat = After > kHeartAfter ? Heartbeat(After - kHeartAfter) : 0.f;
		const float Hot = FMath::Clamp(1.f - After / 0.4f, 0.f, 1.f);
		if (bTall)
		{
			Gap = kFateGap;
			At.Y = Screen.Y / 2.f;
		}
		const float Full = bTall ? FMath::Min(Screen.Y * kFateHighest, Screen.X * kFateWidest / Set.WidthOf(Line, 1.f, Gap)) : Fitted(330.f, kFateWidest);
		Height = Full * FMath::Lerp(kSlamFrom, 1.f, In * In) * (0.94f + 0.08f * FMath::Clamp(Shown / 5.f, 0.f, 1.f) + 0.035f * Beat);
		Alpha = FMath::Clamp(Left / kFadeOut, 0.f, 1.f) * In;
		Colours = FSDLetterColours::Blood();
		Colours.Edge = FMath::Lerp(Colours.Edge * (1.f + 0.8f * Beat), FLinearColor(1.f, 0.85f, 0.75f), Hot);
		Colours.Body = FMath::Lerp(Colours.Body, FLinearColor(1.f, 0.12f, 0.05f, 1.f), Hot);
		Colours.Edge.A = Colours.Body.A = 1.f;
		Colours.Glow.A = FMath::Clamp(0.45f + 0.55f * FMath::Max(Beat, Hot), 0.f, 1.f);
		const FVector2D Word(Set.WidthOf(Line, Height, Gap), Height);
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
				Set.Draw(C, Line, At + Off * (5.f + 12.f * Beat + 40.f * Hot), Height, Colours, Alpha * 0.22f, Gap);
			}
		}
		break;
	}
	case ESDAnnounceStyle::Winner:
	{
		// beside its picture: the name big, WINS spread out under it and closing up, then the note, each in its turn
		Height = Fitted(190.f, kWinnerWide) * (1.f + 0.12f * (1.f - EaseOut(Shown / 0.3f)));
		At = FVector2D(Screen.X * (Call.Small == TEXT("RIGHT") ? 1.f - kWinnerAcross : kWinnerAcross), Screen.Y * 0.5f);
		Colours = FSDLetterColours::Pale();
		const float WinsGap = FMath::Lerp(1.3f, 0.7f, EaseOut((Shown - 0.25f) / 0.6f));
		Set.Draw(C, TEXT("WINS"), FVector2D(At.X, At.Y + Height / 2.f + 75.f), 58.f, FSDLetterColours::Blood(), Faded(0.25f), WinsGap);
		if (!Call.Note.IsEmpty())
		{
			Set.Draw(C, Call.Note, FVector2D(At.X, At.Y + Height / 2.f + 165.f), 32.f, Colours, Faded(0.55f), 0.3f);
		}
		break;
	}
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
	if (Call.Style == ESDAnnounceStyle::Name)
	{
		DrawName(C, Shown);
	}
	else if (!DrawLettered(C, MiddleOf(Screen)))   // (a letter the set has not got)
	{
		C.StyledText(Call.Big, Font(150), MiddleOf(Screen), Faded(0.f), FVector2D(0.5f, 0.5f), -1.f, ESDTextFill::Fire);
	}
}

void USDAnnouncer::DrawName(const FSDHudCanvas& C, float Shown) const
{
	// slides in from its own side over a red rule that draws itself out under it
	const FVector2D Screen = C.Size();
	const bool bRight = Call.Small == TEXT("RIGHT");
	const float In = EaseOut(Shown / kNameIn);
	const float Alpha = Faded(0.f);
	const float Edge = bRight ? Screen.X - kNameEdge : kNameEdge;
	const float Inwards = bRight ? -1.f : 1.f;
	const FVector2D Foot(Edge - Inwards * 60.f * (1.f - In), Screen.Y * kNameY);
	const FSlateFontInfo Look = USDScreenWidget::MenuFont(kNameText, true, 120);
	C.ShadowText(Call.Big, Look, Foot, FLinearColor(0.96f, 0.96f, 0.96f, Alpha), FVector2D(bRight ? 1.f : 0.f, 1.f));
	const float Long = (float(FSDHudCanvas::Measure(Call.Big, Look).X) + 60.f) * In;
	C.Box(FVector2D(bRight ? Edge - Long : Edge, Foot.Y + 8.f), FVector2D(Long, 4.f), FLinearColor(0.9f, 0.1f, 0.08f, Alpha), 1);
}
