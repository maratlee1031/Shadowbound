#include "SDPicturePage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "SDControls.h"
#include "SDEmblemColumn.h"
#include "SDGameInstance.h"
#include "SDProfile.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;
using sd::story::PlayerRecord;

namespace
{
	constexpr double kLeftX = kMargin + kIndent;
	constexpr double kTop = 210.0;
	constexpr double kLarge = 560.0;
	constexpr double kGridX = kLeftX + kLarge + 90.0;
	constexpr double kTile = 200.0;
	constexpr double kStepX = 236.0;
	constexpr double kStepY = 270.0;
	constexpr int32 kColumns = 4;
	constexpr int32 kMost = 8;           // tiles
	constexpr double kClosest = 5.0;     // the zoom's end
	constexpr double kZoomStep = 1.18;
	constexpr double kSpeed = 0.55;      // squares a second the photo moves
	const FLinearColor kTileBack(0.02f, 0.02f, 0.024f, 0.9f);
}

void USDPicturePage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.6f), kTopLeft, FVector2D(960.0, 540.0), FVector2D(8000.0, 4000.0));
	if (USDGameInstance* GI = USDGameInstance::Get(this))
	{
		for (const FSDCharacterInfo& Info : GI->GetRoster())
		{
			if (UTexture2D* Face = Info.IsPlayable() ? USDEmblemColumn::PictureOf(Info.Id) : nullptr)
			{
				Faces.Add(Face);
				Fighters.Add({FTile::EKind::Fighter, Info.Id, Info.DisplayName().ToUpper(), Face});
			}
		}
	}
	const FVector2D LargeAt(kLeftX, kTop);
	LargeEdge = AddBox(Root, FLinearColor(0.75f, 0.75f, 0.77f), kTopLeft, LargeAt - FVector2D(4.0), FVector2D(kLarge + 8.0), kTopLeft);
	AddBox(Root, FLinearColor(0.01f, 0.01f, 0.012f), kTopLeft, LargeAt, FVector2D(kLarge), kTopLeft);
	Large = AddImage(Root, nullptr, kTopLeft, LargeAt, FVector2D(kLarge), kTopLeft);
	LargeIcon = AddText(Root, TEXT("\xE722"), IconFont(110), kGrey, kTopLeft, LargeAt + FVector2D(kLarge / 2));
	for (int32 i = 0; i < kMost; ++i)
	{
		const FVector2D Corner(kGridX + (i % kColumns) * kStepX, kTop + (i / kColumns) * kStepY);
		Edges.Add(AddBox(Root, kDeepRed, kTopLeft, Corner - FVector2D(5.0), FVector2D(kTile + 10.0), kTopLeft));
		Backs.Add(AddBox(Root, kTileBack, kTopLeft, Corner, FVector2D(kTile), kTopLeft));
		Pictures.Add(AddImage(Root, nullptr, kTopLeft, Corner, FVector2D(kTile), kTopLeft));
		Names.Add(AddText(Root, TEXT(""), MenuFont(16, true, 60), kGrey, kTopLeft, Corner + FVector2D(kTile / 2, kTile + 26.0)));
	}
	Camera = AddText(Root, TEXT("\xE722"), IconFont(48), kWhite, kTopLeft, FVector2D(kGridX + kTile / 2, kTop + kTile / 2));
	Words = AddText(Root, TEXT(""), MenuFont(19), kGrey, kTopLeft, FVector2D(kLeftX, kTop + kLarge + 44.0), kLeft);
	CutWords = AddText(Root, TEXT(""), MenuFont(21), kWhite, kTopLeft, FVector2D(kGridX, kTop + kLarge / 2), kLeft);
	AddHint(CutWords, TEXT("Move it with the stick or the arrow keys.\n\n{LB}  Further away\n{RB}  Closer\n\n{A}  Use this picture\n{B}  Cancel"));
}

void USDPicturePage::OnOpened()
{
	bCutting = bAsk = false;
	Problem.Reset();
	Lay();
	const USDProfile* Profile = USDProfile::Get(this);
	const FString Now = Profile ? Profile->Picture() : FString();
	At = FMath::Max(0, Tiles.IndexOfByPredicate([&](const FTile& T)
	{
		return T.Kind == FTile::EKind::Mine ? Now == UTF8_TO_TCHAR(PlayerRecord::kPhoto) : T.Kind == FTile::EKind::Fighter && T.Fighter == Now;
	}));
	Refresh();
}

void USDPicturePage::Lay()
{
	Tiles.Reset();
	const USDProfile* Profile = USDProfile::Get(this);
	UTexture2D* Mine = Profile ? Profile->Photo() : nullptr;
	Tiles.Add({FTile::EKind::New, FString(), Mine ? TEXT("NEW PHOTO") : TEXT("YOUR PHOTO"), nullptr});
	if (Mine)
	{
		Tiles.Add({FTile::EKind::Mine, FString(), TEXT("YOUR PHOTO"), Mine});
	}
	Tiles.Append(Fighters);
	Tiles.SetNum(FMath::Min(Tiles.Num(), kMost));
}

void USDPicturePage::Refresh()
{
	auto Show = [](UWidget* W, bool bIt) { W->SetVisibility(bIt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden); };
	for (int32 i = 0; i < kMost; ++i)
	{
		const bool bTile = !bCutting && Tiles.IsValidIndex(i);
		Show(Edges[i], bTile && i == At);
		Show(Backs[i], bTile);
		Show(Names[i], bTile);
		Show(Pictures[i], bTile && Tiles[i].Picture);
		if (!bTile) continue;
		if (Tiles[i].Picture) Pictures[i]->SetBrushResourceObject(Tiles[i].Picture);
		Pictures[i]->SetColorAndOpacity(i == At ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f));
		SetText(Names[i], Tiles[i].Name);
		SetTextColor(Names[i], i == At ? kWhite : kGrey);
	}
	Show(Camera, !bCutting);
	Show(CutWords, bCutting);
	SetTextColor(Camera, At == 0 ? kWhite : kGrey);
	LargeEdge->SetBrushColor(bCutting ? kDeepRed : FLinearColor(0.75f, 0.75f, 0.77f));
	if (bCutting)
	{
		Show(Large, true);
		Show(LargeIcon, false);
		SetText(Words, FString());
		ShowCut();
		return;
	}
	const FTile& Now = Tiles[At];
	Show(Large, Now.Picture != nullptr);
	Show(LargeIcon, Now.Picture == nullptr);
	FSlateBrush Whole;
	Whole.SetResourceObject(Now.Picture);
	Large->SetBrush(Whole);
	SetText(Words, !Problem.IsEmpty() ? Problem : Now.Kind == FTile::EKind::New ? FString(TEXT("Choose a photo from this computer. A window opens for it.")) : FString());
	SetTextColor(Words, Problem.IsEmpty() ? kGrey : kRed);
}

void USDPicturePage::ShowCut()
{
	const FVector2D All(Photo.Size());
	const double Side = FMath::Min(All.X, All.Y) / Zoom;
	Middle.X = FMath::Clamp(Middle.X, Side / 2, All.X - Side / 2);
	Middle.Y = FMath::Clamp(Middle.Y, Side / 2, All.Y - Side / 2);
	FSlateBrush Part;
	Part.SetResourceObject(PhotoTexture);
	Part.SetUVRegion(FBox2d((Middle - FVector2D(Side / 2)) / All, (Middle + FVector2D(Side / 2)) / All));
	Large->SetBrush(Part);
}

void USDPicturePage::AskForPhoto()
{
	const FString File = FSDPhoto::Ask();
	Problem.Reset();
	if (!File.IsEmpty())
	{
		if (Photo.Read(File))
		{
			PhotoTexture = Photo.MakeTexture();
			bCutting = true;
			Zoom = 1.0;
			Middle = FVector2D(Photo.Size()) / 2.0;
		}
		else
		{
			Problem = TEXT("That file could not be read as a picture.");
		}
	}
	Refresh();
}

void USDPicturePage::Update(float DeltaTime, bool bOpen)
{
	if (!bOpen)
	{
		return;
	}
	if (bAsk)
	{
		bAsk = false;
		AskForPhoto();
		return;
	}
	if (bCutting)
	{
		// (the picture goes where it is pushed; the stick up is y up)
		const sd::fight::FrameInput In = FSDControls::Get().Fight(0);
		if (In.x != 0 || In.y != 0)
		{
			const double Step = kSpeed * FMath::Min(DeltaTime, 0.05f) * FMath::Min(Photo.Size().X, Photo.Size().Y) / Zoom;
			Middle += FVector2D(-In.x, In.y) * Step;
			ShowCut();
		}
	}
}

void USDPicturePage::Choose()
{
	USDProfile* Profile = USDProfile::Get(this);
	const FTile& Now = Tiles[At];
	if (Now.Kind == FTile::EKind::New)
	{
		bAsk = true;
		return;
	}
	if (Profile)
	{
		Profile->SetPicture(Now.Kind == FTile::EKind::Mine ? FString(UTF8_TO_TCHAR(PlayerRecord::kPhoto)) : Now.Fighter);
	}
	Leave();
}

void USDPicturePage::Leave()
{
	PhotoTexture = nullptr;
	Photo = FSDPhoto();
	if (TitleScreen) TitleScreen->OpenProfile();
}

bool USDPicturePage::OnCutInput(ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::PrevTab: Zoom = FMath::Max(1.0, Zoom / kZoomStep); break;
	case ESDMenuInput::NextTab: Zoom = FMath::Min(kClosest, Zoom * kZoomStep); break;
	case ESDMenuInput::Confirm:
		if (USDProfile* Profile = USDProfile::Get(this))
		{
			Profile->SetPhoto(Photo.Cut(Middle, FMath::Min(Photo.Size().X, Photo.Size().Y) / Zoom));
		}
		Leave();
		return true;
	case ESDMenuInput::Back:
		bCutting = false;
		Refresh();
		return true;
	default: return false;   // (moved while it is held: Update)
	}
	ShowCut();
	return true;
}

bool USDPicturePage::OnMenuInput(int32 From, ESDMenuInput Input)
{
	if (bCutting)
	{
		return OnCutInput(Input);
	}
	int32 To = At;
	switch (Input)
	{
	case ESDMenuInput::Left: To = At - 1; break;
	case ESDMenuInput::Right: To = At + 1; break;
	case ESDMenuInput::Up: To = At - kColumns; break;
	case ESDMenuInput::Down: To = At + kColumns < Tiles.Num() ? At + kColumns : At < kColumns ? Tiles.Num() - 1 : At; break;
	case ESDMenuInput::Confirm: Choose(); return true;
	case ESDMenuInput::Back: Leave(); return true;
	default: return false;
	}
	if (!Tiles.IsValidIndex(To) || To == At)
	{
		return false;
	}
	At = To;
	Problem.Reset();
	Refresh();
	return true;
}
