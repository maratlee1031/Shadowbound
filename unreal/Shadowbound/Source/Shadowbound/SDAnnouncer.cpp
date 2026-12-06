#include "SDAnnouncer.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float kSettle = 0.18f;   // seconds the word takes to shrink to its size
	constexpr float kFadeOut = 0.3f;
}

void USDAnnouncer::Say(const FString& InWord, const FLinearColor& InColor, float Seconds, const FString& Voice)
{
	Word = InWord;
	Color = InColor;
	Total = Left = FMath::Max(0.1f, Seconds);
	if (Voice.IsEmpty())
	{
		return;
	}
	const FString Package = TEXT("/Game/SD/Sounds/Announcer/") + Voice;
	if (FPackageName::DoesPackageExist(Package))
	{
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Voice)))
		{
			UGameplayStatics::PlaySound2D(this, Sound);
		}
	}
}

void USDAnnouncer::Advance(float DeltaSeconds)
{
	Left = FMath::Max(0.f, Left - DeltaSeconds);
}

void USDAnnouncer::Draw(const FSDHudCanvas& C) const
{
	if (Left <= 0.f || Word.IsEmpty())
	{
		return;
	}
	const float Shown = Total - Left;
	const float In = FMath::Clamp(Shown / kSettle, 0.f, 1.f);
	const float Out = FMath::Clamp(Left / kFadeOut, 0.f, 1.f);
	// comes in at 1.4 times its size and settles
	const float Scale = FMath::Lerp(1.4f, 1.f, FMath::SmoothStep(0.f, 1.f, In));
	const float Alpha = FMath::Min(In * 2.f, 1.f) * Out;
	const FVector2D Middle(C.Size().X / 2.f, C.Size().Y * 0.42f);
	const FSlateFontInfo WordFont = Font(int32(76.f * Scale));
	C.StyledText(Word, WordFont, Middle, Alpha, FVector2D(0.5f, 0.5f));
	// a thin line out from each side of the word, fading away, with a dot next to the word; the lines
	// grow out as the word comes in
	const float HalfWord = FSDHudCanvas::Measure(Word, FSDHudCanvas::Styled(WordFont)).X / 2.f;
	const float Reach = 260.f * FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Shown / 0.35f, 0.f, 1.f));
	constexpr int32 kPieces = 16;
	for (int32 s = 0; s < 2; ++s)
	{
		const float Dir = s == 0 ? -1.f : 1.f;
		const float Start = Middle.X + Dir * (HalfWord + 26.f);
		C.Circle(FVector2D(Start, Middle.Y), 9.f, FLinearColor(0.01f, 0.01f, 0.015f, 0.9f * Alpha), 0);
		C.Circle(FVector2D(Start, Middle.Y), 6.f, FLinearColor(1.f, 1.f, 1.f, Alpha), 1);
		for (int32 p = 0; p < kPieces; ++p)
		{
			const float Len = Reach / kPieces;
			const float X0 = Start + Dir * (14.f + p * Len);
			const float Fade = 1.f - float(p) / kPieces;
			C.Box(FVector2D(Dir > 0.f ? X0 : X0 - Len, Middle.Y - 2.f), FVector2D(Len + 0.5f, 4.f), FLinearColor(0.f, 0.f, 0.f, 0.6f * Fade * Alpha));
			C.Box(FVector2D(Dir > 0.f ? X0 : X0 - Len, Middle.Y - 1.f), FVector2D(Len + 0.5f, 2.f), FLinearColor(1.f, 1.f, 1.f, Fade * Alpha), 1);
		}
	}
}
