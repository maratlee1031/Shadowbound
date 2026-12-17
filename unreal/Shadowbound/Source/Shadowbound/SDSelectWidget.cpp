#include "SDSelectWidget.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "SDStagePicker.h"

namespace
{
	const FLinearColor kSideColor[2] = {FLinearColor(0.9f, 0.1f, 0.08f), FLinearColor(0.2f, 0.45f, 1.f)};
	const FLinearColor kBoth(0.7f, 0.3f, 0.9f);
	const FLinearColor kWhite(0.95f, 0.95f, 0.95f);
	const FLinearColor kGrey(0.6f, 0.6f, 0.62f);
	const FLinearColor kSlot(0.05f, 0.05f, 0.055f, 0.85f);

	// the tiles: down the middle of the 1920 x 1080 frame, between the two fighters; one column, or
	// two once the roster is longer than one column holds
	constexpr int32 kMinRows = 5;
	constexpr double kTile = 116.0;
	constexpr double kGap = 12.0;
	constexpr double kFrame = 4.0;      // the cursor's outline
	constexpr double kTitleY = 140.0;   // "SELECT YOUR FIGHTER"
	constexpr double kGridTop = 210.0;
	constexpr double kNamesY = -80.0;   // from the bottom
	constexpr double kSkinY = -128.0;   // the look's name, above the character's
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
	const double Width = kColumns * kTile + (kColumns - 1) * kGap;
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector2D At(-Width / 2 + kTile / 2 + (i % kColumns) * (kTile + kGap), kGridTop + kTile / 2 + (i / kColumns) * (kTile + kGap));
		Frames.Add(AddBox(Root, FLinearColor::Transparent, FVector2D(0.5, 0.0), At, FVector2D(kTile + 2 * kFrame, kTile + 2 * kFrame)));
		AddBox(Root, kSlot, FVector2D(0.5, 0.0), At, FVector2D(kTile, kTile));
		const bool bPlayable = Roster.IsValidIndex(i) && Roster[i].IsPlayable();
		Portraits.Add(bPlayable ? AddImage(Root, nullptr, FVector2D(0.5, 0.0), At, FVector2D(kTile, kTile)) : nullptr);
		if (!bPlayable)
		{
			AddText(Root, TEXT("?"), MenuFont(40, true), FLinearColor(0.25f, 0.25f, 0.27f), FVector2D(0.5, 0.0), At);
		}
	}

	// FRANK  VS  BLADE
	Names[0] = AddText(Root, TEXT(""), MenuFont(38, true, 80), kGrey, FVector2D(0.5, 1.0), FVector2D(-60.0, kNamesY), FVector2D(1.0, 0.5));
	Names[1] = AddText(Root, TEXT(""), MenuFont(38, true, 80), kGrey, FVector2D(0.5, 1.0), FVector2D(60.0, kNamesY), FVector2D(0.0, 0.5));
	Versus = AddText(Root, TEXT("VS"), MenuFont(26, true, 40), kWhite, FVector2D(0.5, 1.0), FVector2D(0.0, kNamesY));
	SkinNames[0] = AddText(Root, TEXT(""), MenuFont(17, true, 120), kGrey, FVector2D(0.5, 1.0), FVector2D(-60.0, kSkinY), FVector2D(1.0, 0.5));
	SkinNames[1] = AddText(Root, TEXT(""), MenuFont(17, true, 120), kGrey, FVector2D(0.5, 1.0), FVector2D(60.0, kSkinY), FVector2D(0.0, 0.5));

	AddText(Root, TEXT("A / ENTER   CONFIRM          B / ESC   BACK          LB RB / Q E   SKIN"), MenuFont(17, false, 40), kGrey, FVector2D(0.0, 1.0),
		FVector2D(80.0, -36.0), FVector2D(0.0, 0.5));

	// last (so over everything): the place to fight in, hidden until both have chosen
	StagePicker = WidgetTree->ConstructWidget<USDStagePicker>(USDStagePicker::StaticClass());
	StagePicker->Init(StageNames);
	StagePicker->BuildNow();
	UCanvasPanelSlot* PickerSlot = Root->AddChildToCanvas(StagePicker);
	PickerSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	PickerSlot->SetOffsets(FMargin(0.f));
	StagePicker->SetVisibility(ESlateVisibility::Hidden);
	Refresh();
}

void USDSelectWidget::ShowStage(int32 Index)
{
	if (!StagePicker)
	{
		return;
	}
	StagePicker->SetVisibility(StageNames.IsValidIndex(Index) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	StagePicker->ShowChoice(Index);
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

void USDSelectWidget::SetPortrait(int32 Tile, UTexture* Picture)
{
	if (Portraits.IsValidIndex(Tile) && Portraits[Tile] && Picture)
	{
		Portraits[Tile]->SetBrushResourceObject(Picture);
	}
}

void USDSelectWidget::Refresh()
{
	// in a game against the computer the computer's cursor shows only once the player has chosen
	const bool bShowRight = !bCpu || bLocked[0];
	for (int32 i = 0; i < Frames.Num(); ++i)
	{
		const bool bOn0 = Cursor[0] == i;
		const bool bOn1 = Cursor[1] == i && bShowRight;
		Frames[i]->SetBrushColor(bOn0 && bOn1 ? kBoth : bOn0 ? kSideColor[0] : bOn1 ? kSideColor[1] : FLinearColor::Transparent);
		if (Portraits[i])
		{
			// the tiles under a cursor are lit, the others dimmed
			const float V = bOn0 || bOn1 ? 1.f : 0.55f;
			Portraits[i]->SetColorAndOpacity(FLinearColor(V, V, V));
		}
	}
	for (int32 s = 0; s < 2; ++s)
	{
		const bool bShown = s == 0 || bShowRight;
		const FSDCharacterInfo* Info = bShown && Roster.IsValidIndex(Cursor[s]) ? &Roster[Cursor[s]] : nullptr;
		SetText(Names[s], !Info ? FString(TEXT("?")) : Info->IsPlayable() ? Info->DisplayName() : FString(TEXT("COMING SOON")));
		// a chosen name is white, one still being chosen grey
		SetTextColor(Names[s], bLocked[s] ? kWhite : kGrey);
		// its look, when it has more than one: arrows while it can still be changed
		FString SkinText;
		if (Info && Info->IsPlayable() && Info->SkinCount() > 1)
		{
			SkinText = FString::Printf(TEXT("%s  %d/%d"), *Info->SkinName(Skin[s]), Skin[s] + 1, Info->SkinCount());
			if (!bLocked[s])
			{
				SkinText = FString::Printf(TEXT("<  %s  >"), *SkinText);
			}
		}
		SetText(SkinNames[s], SkinText);
		SetTextColor(SkinNames[s], bLocked[s] ? kWhite : kGrey);
	}
}

void USDSelectWidget::ShowCursor(int32 Side, int32 Tile)
{
	Cursor[Side] = Tile;
	Refresh();
}

void USDSelectWidget::ShowSkin(int32 Side, int32 InSkin)
{
	Skin[Side] = InSkin;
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
	if (bVersus)
	{
		// both have chosen: "VS" swells once
		VersusTime += DeltaTime;
		const float U = FMath::Clamp(VersusTime / 0.3f, 0.f, 1.f);
		Versus->SetRenderScale(FVector2D(1.f + 0.6f * FMath::Sin(U * PI)));
	}
}
