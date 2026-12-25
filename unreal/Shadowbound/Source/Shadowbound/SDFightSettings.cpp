#include "SDFightSettings.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "SDSettingsPage.h"

using namespace SDTitleLook;

void USDFightSettings::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.9f), FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(6000.0, 4000.0));
	Page = WidgetTree->ConstructWidget<USDSettingsPage>(USDSettingsPage::StaticClass());
	Page->SetOnLeave(Leave);
	Page->BuildNow();
	UCanvasPanelSlot* Whole = Root->AddChildToCanvas(Page);
	Whole->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	Whole->SetOffsets(FMargin(0.f));
	AddText(Root, Page->Heading(), MenuFont(34, true), kWhite, kTopLeft, FVector2D(kMargin, 78.0), kLeft);
	AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0), FVector2D(kMargin, -36.0), FVector2D(0.0, 0.5)),
		TEXT("UP DOWN   CHOOSE          LEFT RIGHT   CHANGE          {B}   BACK"));
	Page->OnOpened();
}

bool USDFightSettings::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	return Page && Page->OnMenuInput(Player, Input);
}
