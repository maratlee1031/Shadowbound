#include "SDTitleWidget.h"

#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "SDTitleGameMode.h"

namespace
{
	const FLinearColor kWhite(0.95f, 0.93f, 0.9f);
	const FLinearColor kDim(0.55f, 0.52f, 0.5f);
	const FLinearColor kPick(1.f, 0.78f, 0.25f);
	constexpr float kFadeIn = 1.6f;
}

const TCHAR* USDTitleWidget::LabelOf(EItem Item)
{
	switch (Item)
	{
	case EItem::VersusCpu: return TEXT("VERSUS CPU");
	case EItem::VersusPlayer: return TEXT("VERSUS PLAYER");
	case EItem::Quit: return TEXT("QUIT");
	default: return TEXT("");
	}
}

void USDTitleWidget::BuildLayout(UCanvasPanel* Root)
{
	Title = AddText(Root, TEXT("SILHOUETTE DUEL"), 104, kWhite, FVector2D(0.5, 0.16), FVector2D(0.0, 0.0));
	Prompt = AddText(Root, TEXT("PRESS ANY BUTTON"), 34, kWhite, FVector2D(0.5, 0.86), FVector2D(0.0, 0.0));
	for (int32 i = 0; i < int32(EItem::Count); ++i)
	{
		Items.Add(AddText(Root, LabelOf(EItem(i)), 40, kDim, FVector2D(0.5, 0.72), FVector2D(0.0, i * 62.0)));
	}
	Title->SetFont(TitleFont(128));
	Title->SetRenderOpacity(0.f);
	ShowMenu(false);
}

void USDTitleWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	const float Fade = FMath::Clamp(Time / kFadeIn, 0.f, 1.f);
	Title->SetRenderOpacity(Fade);
	if (!bMenuOpen)
	{
		// blinks once the title is in
		const float Blink = 0.5f + 0.5f * FMath::Cos(Time * 4.f);
		Prompt->SetRenderOpacity(Time < kFadeIn ? 0.f : 0.25f + 0.75f * Blink);
	}
}

void USDTitleWidget::ShowMenu(bool bShow)
{
	bMenuOpen = bShow;
	Prompt->SetVisibility(bShow ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		Items[i]->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		const bool bPick = i == Selected;
		SetText(Items[i], bPick ? FString::Printf(TEXT("> %s <"), LabelOf(EItem(i))) : FString(LabelOf(EItem(i))));
		SetTextColor(Items[i], bPick ? kPick : kDim);
	}
}

bool USDTitleWidget::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (Time < 0.4f)
	{
		return false;
	}
	if (!bMenuOpen)
	{
		// any button: the menu (and the title shows in full at once)
		Time = FMath::Max(Time, kFadeIn + 0.5f);
		if (Input != ESDMenuInput::Back)
		{
			ShowMenu(true);
		}
		return true;
	}
	const int32 Count = int32(EItem::Count);
	switch (Input)
	{
	case ESDMenuInput::Up: Selected = (Selected + Count - 1) % Count; break;
	case ESDMenuInput::Down: Selected = (Selected + 1) % Count; break;
	case ESDMenuInput::Confirm: Choose(EItem(Selected)); return true;
	case ESDMenuInput::Back: ShowMenu(false); return true;
	default: return false;
	}
	ShowMenu(true);
	return true;
}

void USDTitleWidget::Choose(EItem Item)
{
	ASDTitleGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr;
	if (!GM)
	{
		return;
	}
	switch (Item)
	{
	case EItem::VersusCpu: GM->StartSelect(true); break;
	case EItem::VersusPlayer: GM->StartSelect(false); break;
	case EItem::Quit: GM->QuitGame(); break;
	default: break;
	}
}
