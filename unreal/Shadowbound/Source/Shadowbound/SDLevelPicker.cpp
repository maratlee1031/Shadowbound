#include "SDLevelPicker.h"

#include "SDScreenWidget.h"

namespace
{
	const TCHAR* const kNames[USDLevelPicker::kLevels] = {TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD")};
	constexpr float kWordsUp = 148.f;   // up from the screen's bottom
	constexpr float kApart = 330.f;     // from one word's middle to the next
	constexpr float kLineDown = 40.f;   // the line, under the words' middle
	constexpr float kLineWide = 84.f;
	constexpr float kLineThick = 3.f;
	constexpr float kDim = 0.3f;        // how lit a word not chosen is
}

void USDLevelPicker::DrawChoices(const FSDHudCanvas& Canvas) const
{
	const FVector2D Middle(Canvas.Size().X / 2.f, Canvas.Size().Y - kWordsUp);
	const FSlateFontInfo Font = USDScreenWidget::MenuFont(40, true, 220);
	auto Place = [&Middle](float Of) { return Middle + FVector2D((Of - (kLevels - 1) / 2.f) * kApart, 0.f); };
	for (int32 i = 0; i < kLevels; ++i)
	{
		const float Near = FMath::Clamp(1.f - FMath::Abs(i - At()), 0.f, 1.f);
		Canvas.Text(kNames[i], Font, Place(i), FMath::Lerp(Grey * kDim, White, Near).CopyWithNewOpacity(1.f), FVector2D(0.5, 0.5));
	}
	Canvas.Box(Place(At()) + FVector2D(-kLineWide / 2.f, kLineDown), FVector2D(kLineWide, kLineThick), Red, 1);
}
