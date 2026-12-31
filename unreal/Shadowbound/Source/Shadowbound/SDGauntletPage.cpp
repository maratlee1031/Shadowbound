#include "SDGauntletPage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "SDEmblemColumn.h"
#include "SDGameInstance.h"
#include "SDGauntlet.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;
using sd::fight::Trial;

namespace
{
	constexpr double kX = kMargin + kIndent;
	constexpr double kWordsY = 246.0;
	constexpr double kPowersY = 356.0;
	constexpr double kPowerStep = 550.0, kPowerRow = 116.0;   // three side by side, in two rows
	constexpr double kFacesY = 720.0;    // their middle
	constexpr double kFace = 190.0;
	constexpr double kFaceStep = 262.0;
	constexpr float kDim = 0.45f;        // one that is not chosen
}

void USDGauntletPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.55f), kTopLeft, FVector2D(960.0, 530.0), FVector2D(1740.0, 700.0));
	AddText(Root, TEXT("Choose your fighter. Then beat the others, one duel each, in any order."), MenuFont(25, true), kWhite, kTopLeft, FVector2D(kX, kWordsY), kLeft);
	AddText(Root, TEXT("Every rival has a power, and one simple move that beats it. Win, and the power is yours."), MenuFont(23), kGrey, kTopLeft, FVector2D(kX, kWordsY + 42.0), kLeft);
	USDGameInstance* GI = USDGameInstance::Get(this);
	for (const char* Id : {"knight", "oni", "murdock", "cyborg", "monk", "twinblast"})
	{
		const Trial::Info* Rule = Trial::find(Id);
		if (!Rule) continue;
		const FSDCharacterInfo* Who = GI ? GI->GetRoster().FindByPredicate([Id](const FSDCharacterInfo& C) { return C.Id == UTF8_TO_TCHAR(Id); }) : nullptr;
		const FString Name = (Who ? Who->DisplayName().ToUpper() + TEXT(":  ") : FString()) + UTF8_TO_TCHAR(Rule->name.c_str());
		const double X = kX + Rivals.Num() % 3 * kPowerStep, Y = kPowersY + Rivals.Num() / 3 * kPowerRow;
		Rivals.Add(UTF8_TO_TCHAR(Id));
		Powers.Add(AddBox(Root, kRed, kTopLeft, FVector2D(X, Y), FVector2D(4.0, 26.0), kLeft));
		Powers.Add(AddText(Root, Name, MenuFont(24, true, 120), kWhite, kTopLeft, FVector2D(X + 20.0, Y), kLeft));
		UTextBlock* Text = AddText(Root, UTF8_TO_TCHAR(Rule->does.c_str()), MenuFont(20), kGrey, kTopLeft, FVector2D(X + 20.0, Y + 22.0), kTopLeft);
		Text->SetWrapTextAt(float(kPowerStep - 70.0));
		Powers.Add(Text);
	}
	if (GI)
	{
		for (const FSDCharacterInfo& Who : GI->GetRoster())
		{
			UTexture2D* Face = Who.IsPlayable() ? USDEmblemColumn::PictureOf(Who.Id) : nullptr;
			if (!Face)
			{
				continue;
			}
			const FVector2D Here(kX + kFace / 2 + Ids.Num() * kFaceStep, kFacesY);
			Edges.Add(AddBox(Root, kRed, kTopLeft, Here, FVector2D(kFace + 8.0, kFace + 8.0)));
			Faces.Add(AddImage(Root, Face, kTopLeft, Here, FVector2D(kFace, kFace)));
			Names.Add(AddText(Root, Who.DisplayName().ToUpper(), MenuFont(22, true, 60), kWhite, kTopLeft, Here + FVector2D(0.0, kFace / 2 + 30.0)));
			Ids.Add(Who.Id);
		}
	}
}

void USDGauntletPage::Refresh()
{
	for (int32 i = 0; i < Ids.Num(); ++i)
	{
		const bool bChosen = i == At;
		Edges[i]->SetBrushColor(bChosen ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.12f));
		Faces[i]->SetRenderOpacity(bChosen ? 1.f : kDim);
		SetTextColor(Names[i], bChosen ? kRed : kWhite);
	}
	for (int32 i = 0; i < Powers.Num(); ++i)   // (nobody fights himself)
	{
		Powers[i]->SetRenderOpacity(Ids.IsValidIndex(At) && Ids[At] == Rivals[i / 3] ? 0.15f : 1.f);
	}
}

bool USDGauntletPage::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	switch (Input)
	{
	case ESDMenuInput::Left:
	case ESDMenuInput::Right:
		At = Ids.Num() ? (At + (Input == ESDMenuInput::Left ? Ids.Num() - 1 : 1)) % Ids.Num() : 0;
		break;
	case ESDMenuInput::Confirm:
		if (USDGauntlet* Gauntlet = USDGauntlet::Get(this); Gauntlet && Ids.IsValidIndex(At)) Gauntlet->Start(Ids[At]);
		return true;
	case ESDMenuInput::Back:
		if (TitleScreen) TitleScreen->ShowMenu();
		return true;
	default: return false;
	}
	Refresh();
	return true;
}
