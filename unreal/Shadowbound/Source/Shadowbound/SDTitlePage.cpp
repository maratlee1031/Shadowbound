#include "SDTitlePage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "SDTitleGameMode.h"

using namespace SDTitleLook;

ASDTitleGameMode* USDTitlePage::Mode() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<ASDTitleGameMode>() : nullptr;
}

UWidget* USDTitlePage::AddTabRow(UCanvasPanel* Root, const TArray<const TCHAR*>& Names, TArray<TObjectPtr<UTextBlock>>& Labels,
	TArray<TObjectPtr<UBorder>>& Lines)
{
	bTabs = true;
	// LB | Versus | Practice | Learn | RB in a row that sizes itself; a red line under the chosen tab
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row);
	RowSlot->SetAnchors(FAnchors(0.f, 0.f));
	RowSlot->SetPosition(FVector2D(kMargin + kIndent, 142.0));
	RowSlot->SetAlignment(kLeft);
	RowSlot->SetAutoSize(true);

	auto Key = [this, Row](const TCHAR* Name)
	{
		UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Box->SetBrushColor(FLinearColor(0.7f, 0.7f, 0.72f));
		Box->SetPadding(FMargin(7.f, 1.f));
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Name));
		T->SetFont(MenuFont(12, true));
		T->SetColorAndOpacity(FSlateColor(FLinearColor(0.05f, 0.05f, 0.06f)));
		Box->SetContent(T);
		AddHint(T, Name);
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Box);
		S->SetVerticalAlignment(VAlign_Center);
	};
	auto Divider = [this, Row]()
	{
		UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Line->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.35f));
		Line->SetPadding(FMargin(1.f, 11.f));
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Line);
		S->SetVerticalAlignment(VAlign_Center);
	};

	Key(TEXT("{LB}"));
	for (int32 t = 0; t < Names.Num(); ++t)
	{
		if (t > 0)
		{
			Divider();
		}
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(FText::FromString(Names[t]));
		Label->SetFont(MenuFont(17, true));
		UVerticalBoxSlot* LabelSlot = Column->AddChildToVerticalBox(Label);
		LabelSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 6.f));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		UBorder* Line = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Line->SetBrushColor(kRed);
		Line->SetPadding(FMargin(0.f, 2.f));
		UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(Line);
		LineSlot->SetHorizontalAlignment(HAlign_Fill);
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Column);
		S->SetPadding(FMargin(34.f, 0.f));
		S->SetVerticalAlignment(VAlign_Center);
		Labels.Add(Label);
		Lines.Add(Line);
	}
	Key(TEXT("{RB}"));
	return Row;
}

void USDTitlePage::ShowChosenTab(const TArray<TObjectPtr<UTextBlock>>& Labels, const TArray<TObjectPtr<UBorder>>& Lines, int32 Chosen)
{
	for (int32 t = 0; t < Labels.Num(); ++t)
	{
		Labels[t]->SetColorAndOpacity(FSlateColor(t == Chosen ? kWhite : kGrey));
		Lines[t]->SetBrushColor(t == Chosen ? kRed : FLinearColor::Transparent);
	}
}
