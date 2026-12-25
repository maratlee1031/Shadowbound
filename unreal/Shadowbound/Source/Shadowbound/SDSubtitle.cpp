#include "SDSubtitle.h"

#include "SDFightInterfaces.h"
#include "SDScreenWidget.h"
#include "SDSounds.h"

void USDSubtitle::Advance(float DeltaSeconds)
{
	const USDSounds* Sounds = USDSounds::Get(this);
	const FString Now = Sounds ? Sounds->Spoken(Showing) : FString();
	if (Now.IsEmpty())
	{
		Showing = 0.f;
		return;
	}
	Words = Now;
	if (const ISDFightHost* Host = ISDFightHost::Get(this))
	{
		const FSDFightStatus S = Host->GetFightStatus();
		Who = S.Winner == 0 || S.Winner == 1 ? S.Fighters[S.Winner].Name.ToUpper() : FString();
	}
}

void USDSubtitle::Draw(const FSDHudCanvas& Canvas) const
{
	if (Showing <= 0.f)
	{
		return;
	}
	const FVector2D Foot(Canvas.Size().X / 2.0, Canvas.Size().Y - 40.0);
	const FVector2D Middle(0.5, 0.5);
	Canvas.ShadowText(Words, USDScreenWidget::MenuFont(32, false, 20), Foot, FLinearColor(0.95f, 0.95f, 0.95f, Showing), Middle, 2.f);
	Canvas.ShadowText(Who, USDScreenWidget::MenuFont(16, true, 320), Foot - FVector2D(0.0, 42.0), FLinearColor(0.7f, 0.7f, 0.72f, Showing), Middle, 2.f);
}
