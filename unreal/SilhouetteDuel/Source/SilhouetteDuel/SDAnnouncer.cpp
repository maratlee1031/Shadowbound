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
	FLinearColor Shade = Color;
	Shade.A = FMath::Min(In * 2.f, 1.f) * Out;
	const FVector2D Middle(C.Size().X / 2.f, C.Size().Y * 0.4f);
	C.ShadowText(Word, BigFont(int32(110.f * Scale)), Middle, Shade, FVector2D(0.5f, 0.5f), 5.f);
}
