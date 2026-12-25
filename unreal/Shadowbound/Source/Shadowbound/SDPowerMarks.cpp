#include "SDPowerMarks.h"

#include "SDScreenWidget.h"

void USDPowerMarks::Draw(const FSDHudCanvas& Canvas) const
{
	const FSlateFontInfo Letters = USDScreenWidget::MenuFont(17, true, 120);
	const FLinearColor White(0.95f, 0.95f, 0.95f), Grey(0.62f, 0.62f, 0.64f), Red(0.9f, 0.1f, 0.08f);
	float X = 0.f;
	for (const FSDPowerStatus& P : Powers)
	{
		const float Wide = FSDHudCanvas::Measure(P.Name, Letters).X;
		const float Left = FromOuter(Canvas, X, Wide);
		const bool bFull = P.Ready >= 1.f;
		Canvas.ShadowText(P.Name, Letters, FVector2D(Left, 0.0), bFull ? White : Grey, FVector2D::ZeroVector, 2.f);
		if (P.bWaits)
		{
			Canvas.Box(FVector2D(Left, 27.0), FVector2D(Wide, 3.0), FLinearColor(0.f, 0.f, 0.f, 0.6f));
			const float Part = Wide * FMath::Clamp(P.Ready, 0.f, 1.f);
			Canvas.Box(FVector2D(Side == 0 ? Left : Left + Wide - Part, 27.0), FVector2D(Part, 3.0), bFull ? Red : Grey, 1);
		}
		X += Wide + 26.f;
	}
}
