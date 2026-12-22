#include "SDSelectWidget.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "SDControls.h"
#include "SDEmblemColumn.h"

namespace
{
	const FLinearColor kSideColor[2] = {FLinearColor(0.9f, 0.1f, 0.08f), FLinearColor(0.2f, 0.45f, 1.f)};
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.6f, 0.6f, 0.62f);

	// the tiles: down the middle of the 1920 x 1080 frame, between the two fighters; one column, or
	// two once the roster is longer than one column holds
	constexpr int32 kMinRows = 5;
	constexpr double kTile = 132.0;
	constexpr double kGap = 14.0;
	constexpr double kTitleY = 140.0;   // "SELECT YOUR FIGHTER"
	constexpr double kGridTop = 210.0;
	constexpr double kNamesY = -80.0;   // from the bottom
}

int32 USDSelectWidget::GetColumns() const
{
	return Roster.Num() > kMinRows ? 2 : 1;
}

void USDSelectWidget::Init(const TArray<FSDCharacterInfo>& InRoster, bool bVersusCpu)
{
	Roster = InRoster;
	bCpu = bVersusCpu;
}

void USDSelectWidget::BuildLayout(UCanvasPanel* Root)
{
	// first (so behind everything): the two halves of the screen, each side's camera's picture
	for (int32 s = 0; s < 2; ++s)
	{
		Halves[s] = AddImage(Root, nullptr, FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D(1.0, 1.0), FVector2D::ZeroVector);
		UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Halves[s]->Slot);
		Slot->SetAnchors(FAnchors(s * 0.5f, 0.f, 0.5f + s * 0.5f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	}
	AddText(Root, TEXT("SELECT YOUR FIGHTER"), MenuFont(20, true, 200), kGrey, FVector2D(0.5, 0.0), FVector2D(0.0, kTitleY));

	const int32 kColumns = GetColumns();
	// at least a column's worth of tiles, and whole rows
	const int32 Count = FMath::DivideAndRoundUp(FMath::Max(Roster.Num(), kMinRows), kColumns) * kColumns;
	TArray<FString> IconNames;   // each fighter's emblem is named after it
	for (int32 i = 0; i < Count; ++i)
	{
		IconNames.Add(Roster.IsValidIndex(i) && Roster[i].IsPlayable() ? Roster[i].Id : FString());
	}
	Emblems = WidgetTree->ConstructWidget<USDEmblemColumn>(USDEmblemColumn::StaticClass());
	Emblems->Init(IconNames, kColumns, kTile, kGap);
	UCanvasPanelSlot* EmblemSlot = Root->AddChildToCanvas(Emblems);
	EmblemSlot->SetAnchors(FAnchors(0.5f, 0.f));
	EmblemSlot->SetAlignment(FVector2D(0.5, 0.0));
	EmblemSlot->SetPosition(FVector2D(0.0, kGridTop - USDEmblemColumn::Margin));
	EmblemSlot->SetSize(Emblems->GetFullSize());

	// FRANK  VS  BLADE
	Names[0] = AddText(Root, TEXT(""), MenuFont(38, true, 80), kGrey, FVector2D(0.5, 1.0), FVector2D(-60.0, kNamesY), FVector2D(1.0, 0.5));
	Names[1] = AddText(Root, TEXT(""), MenuFont(38, true, 80), kGrey, FVector2D(0.5, 1.0), FVector2D(60.0, kNamesY), FVector2D(0.0, 0.5));
	Versus = AddText(Root, TEXT("VS"), MenuFont(26, true, 40), kWhite, FVector2D(0.5, 1.0), FVector2D(0.0, kNamesY));

	for (int32 s = 0; s < 2 && !bCpu; ++s)
	{
		Holding[s] = AddText(Root, TEXT(""), MenuFont(15, true, 120), kSideColor[s], FVector2D(0.5, 1.0), FVector2D(s == 0 ? -60.0 : 60.0, kNamesY - 48.0),
			FVector2D(s == 0 ? 1.0 : 0.0, 0.5));
	}

	Hints = AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0),
		FVector2D(80.0, -36.0), FVector2D(0.0, 0.5)), TEXT("{A}   CONFIRM          {B}   BACK"));

	// last (so over everything): the choices that come once both have chosen
	LevelPicker = WidgetTree->ConstructWidget<USDLevelPicker>(USDLevelPicker::StaticClass());
	AddStrip(Root, LevelPicker);
	StagePicker = WidgetTree->ConstructWidget<USDStagePicker>(USDStagePicker::StaticClass());
	StagePicker->Init(StageCards);
	AddStrip(Root, StagePicker);
	Refresh();
}

void USDSelectWidget::AddStrip(UCanvasPanel* Root, USDSelectStrip* Strip)
{
	UCanvasPanelSlot* StripSlot = Root->AddChildToCanvas(Strip);
	StripSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	StripSlot->SetOffsets(FMargin(0.f));
	Strip->SetVisibility(ESlateVisibility::Hidden);
}

void USDSelectWidget::ShowStrip(USDSelectStrip* Strip, int32 Index)
{
	if (!Strip)
	{
		return;
	}
	Strip->ShowChoice(Index);
	const bool bStrip = Index >= 0;
	Strip->SetVisibility(bStrip ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	// the strip takes the bottom of the screen: the names and buttons under it go meanwhile
	for (UWidget* Under : TArray<UWidget*>{Names[0], Names[1], Versus, Hints, Holding[0], Holding[1]})
	{
		if (Under)
		{
			Under->SetRenderOpacity(bStrip ? 0.f : 1.f);
		}
	}
}

void USDSelectWidget::SetHalves(UTexture* Left, UTexture* Right)
{
	UTexture* Pictures[2] = {Left, Right};
	for (int32 s = 0; s < 2; ++s)
	{
		if (Halves[s] && Pictures[s])
		{
			Halves[s]->SetBrushResourceObject(Pictures[s]);
		}
	}
}

void USDSelectWidget::Refresh()
{
	// in a game against the computer the computer's cursor shows only once the player has chosen
	const bool bShowRight = !bCpu || bLocked[0];
	if (Emblems)
	{
		Emblems->ShowCursors(Cursor[0], bShowRight ? Cursor[1] : -1);
		Emblems->ShowLocked(0, bLocked[0]);
		Emblems->ShowLocked(1, bLocked[1]);
	}
	for (int32 s = 0; s < 2; ++s)
	{
		const bool bShown = s == 0 || bShowRight;
		const FSDCharacterInfo* Info = bShown && Roster.IsValidIndex(Cursor[s]) ? &Roster[Cursor[s]] : nullptr;
		SetText(Names[s], !Info ? FString(TEXT("?")) : Info->IsPlayable() ? Info->DisplayName() : FString(TEXT("COMING SOON")));
		// a chosen name is white, one still being chosen grey
		SetTextColor(Names[s], bLocked[s] ? kWhite : kGrey);
	}
}

void USDSelectWidget::ShowCursor(int32 Side, int32 Tile)
{
	Cursor[Side] = Tile;
	Refresh();
}

void USDSelectWidget::ShowLocked(int32 Side, bool bInLocked)
{
	bLocked[Side] = bInLocked;
	Refresh();
}

void USDSelectWidget::ShowVersus()
{
	bVersus = true;
	VersusTime = 0.f;
	SetTextColor(Versus, kSideColor[0]);
}

void USDSelectWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	for (int32 s = 0; s < 2; ++s)
	{
		if (Holding[s])
		{
			SetText(Holding[s], FString::Printf(TEXT("PLAYER %d    %s"), s + 1, *FSDControls::Get().Holds(s)));   // (a pad may come or go)
		}
	}
	if (Emblems)
	{
		Emblems->Advance(DeltaTime);   // its light sweeping, the chosen tiles glowing, a choice's sparkles
	}
	for (USDSelectStrip* Strip : TArray<USDSelectStrip*>{LevelPicker, StagePicker})
	{
		if (Strip && Strip->IsVisible())
		{
			Strip->Advance(DeltaTime);   // (sliding to the choice)
		}
	}
	if (bVersus)
	{
		// both have chosen: "VS" swells once
		VersusTime += DeltaTime;
		const float U = FMath::Clamp(VersusTime / 0.3f, 0.f, 1.f);
		Versus->SetRenderScale(FVector2D(1.f + 0.6f * FMath::Sin(U * PI)));
	}
}
