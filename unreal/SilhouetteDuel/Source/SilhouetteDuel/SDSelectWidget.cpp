#include "SDSelectWidget.h"

#include "Components/Border.h"
#include "Components/TextBlock.h"

namespace
{
	const FLinearColor kSideColor[2] = {FLinearColor(0.95f, 0.2f, 0.12f), FLinearColor(0.2f, 0.45f, 1.f)};
	const FLinearColor kBoth(0.75f, 0.3f, 0.9f);
	const FLinearColor kTile(0.08f, 0.08f, 0.09f, 0.92f);
	const FLinearColor kTileLocked(0.04f, 0.04f, 0.045f, 0.92f);
	const FLinearColor kWhite(0.95f, 0.93f, 0.9f);
	const FLinearColor kGrey(0.4f, 0.4f, 0.42f);
	const FVector2D kTileSize(210.0, 120.0);
	constexpr double kTileGap = 18.0;
	constexpr double kFrame = 6.0;   // the outline's width
}

void USDSelectWidget::Init(const TArray<FSDCharacterInfo>& InRoster, bool bVersusCpu)
{
	Roster = InRoster;
	bCpu = bVersusCpu;
}

void USDSelectWidget::BuildLayout(UCanvasPanel* Root)
{
	AddText(Root, TEXT("SELECT YOUR FIGHTER"), 54, kWhite, FVector2D(0.5, 0.0), FVector2D(0.0, 70.0))->SetFont(TitleFont(80));

	// the tiles, in one row centred at the bottom
	const int32 N = Roster.Num();
	const double RowWidth = N * kTileSize.X + (N - 1) * kTileGap;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector2D At(-RowWidth / 2 + i * (kTileSize.X + kTileGap) + kTileSize.X / 2, -150.0);
		Frames.Add(AddBox(Root, FLinearColor::Transparent, FVector2D(0.5, 1.0), At, kTileSize + FVector2D(2 * kFrame, 2 * kFrame)));
		UBorder* Tile = AddBox(Root, Roster[i].IsPlayable() ? kTile : kTileLocked, FVector2D(0.5, 1.0), At, kTileSize);
		UTextBlock* Label = AddText(Root, Roster[i].IsPlayable() ? Roster[i].DisplayName() : TEXT("?"), 30,
			Roster[i].IsPlayable() ? kWhite : kGrey, FVector2D(0.5, 1.0), At);
		(void)Label;
		Tiles.Add(Tile);
	}

	// each side's name plate: left for side 0, right for side 1
	for (int32 s = 0; s < 2; ++s)
	{
		const FVector2D Anchor(s == 0 ? 0.05 : 0.95, 0.25);
		const FVector2D Align(s == 0 ? 0.0 : 1.0, 0.5);
		Tags[s] = AddText(Root, s == 0 ? TEXT("1P") : (bCpu ? TEXT("CPU") : TEXT("2P")), 34, kSideColor[s], Anchor, FVector2D(0.0, -62.0), Align);
		Names[s] = AddText(Root, TEXT(""), 64, kWhite, Anchor, FVector2D(0.0, 0.0), Align);
		Ready[s] = AddText(Root, TEXT("READY"), 34, kSideColor[s], Anchor, FVector2D(0.0, 62.0), Align);
		Ready[s]->SetVisibility(ESlateVisibility::Hidden);
	}
	Versus = AddText(Root, TEXT("VS"), 180, kWhite, FVector2D(0.5, 0.42), FVector2D(0.0, 0.0));
	Versus->SetFont(TitleFont(240));
	Versus->SetVisibility(ESlateVisibility::Hidden);
	AddText(Root, TEXT("MOVE  stick / arrows      CHOOSE  A / Enter      BACK  B / Esc"), 20, kGrey, FVector2D(0.5, 1.0), FVector2D(0.0, -40.0));
	RefreshTiles();
}

void USDSelectWidget::RefreshTiles()
{
	for (int32 i = 0; i < Frames.Num(); ++i)
	{
		const bool bOn[2] = {Cursor[0] == i, Cursor[1] == i};
		// in a game against the computer the computer's cursor shows only once the player has chosen
		const bool bShowRight = !bCpu || bLocked[0];
		FLinearColor C = FLinearColor::Transparent;
		if (bOn[0] && bOn[1] && bShowRight) C = kBoth;
		else if (bOn[0]) C = kSideColor[0];
		else if (bOn[1] && bShowRight) C = kSideColor[1];
		Frames[i]->SetBrushColor(C);
	}
	for (int32 s = 0; s < 2; ++s)
	{
		if (!Names[s])
		{
			continue;
		}
		const bool bShown = s == 0 || !bCpu || bLocked[0];
		const FSDCharacterInfo* Info = Roster.IsValidIndex(Cursor[s]) ? &Roster[Cursor[s]] : nullptr;
		SetText(Names[s], !bShown || !Info ? FString() : Info->IsPlayable() ? Info->DisplayName() : FString(TEXT("COMING SOON")));
		Ready[s]->SetVisibility(bLocked[s] ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void USDSelectWidget::ShowCursor(int32 Side, int32 Tile)
{
	Cursor[Side] = Tile;
	RefreshTiles();
}

void USDSelectWidget::ShowLocked(int32 Side, bool bInLocked)
{
	bLocked[Side] = bInLocked;
	RefreshTiles();
}

void USDSelectWidget::ShowVersus()
{
	bVersus = true;
	VersusTime = 0.f;
	Versus->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USDSelectWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Time += DeltaTime;
	// the cursors' outlines pulse a little
	for (UBorder* F : Frames)
	{
		F->SetRenderOpacity(0.75f + 0.25f * FMath::Cos(Time * 6.f));
	}
	if (bVersus)
	{
		// "VS" slams in: big, then settles
		VersusTime += DeltaTime;
		const float U = FMath::Clamp(VersusTime / 0.25f, 0.f, 1.f);
		const float Scale = FMath::Lerp(2.5f, 1.f, U);
		Versus->SetRenderScale(FVector2D(Scale, Scale));
		Versus->SetRenderOpacity(U);
	}
}
