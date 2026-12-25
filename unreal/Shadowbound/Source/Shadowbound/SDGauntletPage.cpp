#include "SDGauntletPage.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "SDEmblemColumn.h"
#include "SDGameInstance.h"
#include "SDGauntlet.h"
#include "SDProfile.h"
#include "SDTitleWidget.h"

using namespace SDTitleLook;
using sd::fight::Power;
using sd::story::GauntletRun;

namespace
{
	constexpr double kX = kMargin + kIndent;
	constexpr double kWordsY = 246.0;
	constexpr double kPowersY = 400.0;
	constexpr double kPowerStep = 520.0;
	constexpr double kFacesY = 700.0;    // their middle
	constexpr double kFace = 190.0;
	constexpr double kFaceStep = 262.0;
	constexpr float kDim = 0.45f;        // one that is not chosen
}

void USDGauntletPage::BuildLayout(UCanvasPanel* Root)
{
	AddBox(Root, FLinearColor(0.f, 0.f, 0.f, 0.55f), kTopLeft, FVector2D(960.0, 530.0), FVector2D(1740.0, 700.0));
	AddText(Root, FString::Printf(TEXT("%d rivals, one round each. Your health carries on."), GauntletRun::kFights), MenuFont(25, true), kWhite, kTopLeft, FVector2D(kX, kWordsY), kLeft);
	AddText(Root, TEXT("Each rival has a power. Beat them and it is yours, or rest instead. One loss ends the run."), MenuFont(23), kGrey, kTopLeft, FVector2D(kX, kWordsY + 42.0), kLeft);
	double X = kX;
	for (const Power::Info& P : Power::all())
	{
		AddBox(Root, kRed, kTopLeft, FVector2D(X, kPowersY), FVector2D(4.0, 26.0), kLeft);
		AddText(Root, USDGauntlet::NameOf(P.id, 1), MenuFont(24, true, 120), kWhite, kTopLeft, FVector2D(X + 20.0, kPowersY), kLeft);
		UTextBlock* Text = AddText(Root, USDGauntlet::TextOf(P.id, 1), MenuFont(20), kGrey, kTopLeft, FVector2D(X + 20.0, kPowersY + 26.0), kTopLeft);
		Text->SetWrapTextAt(float(kPowerStep - 70.0));
		X += kPowerStep;
	}
	if (USDGameInstance* GI = USDGameInstance::Get(this))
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
			Notes.Add(AddText(Root, TEXT(""), MenuFont(18), kGrey, kTopLeft, Here + FVector2D(0.0, kFace / 2 + 60.0)));
			Ids.Add(Who.Id);
		}
	}
}

void USDGauntletPage::Refresh()
{
	const USDProfile* Profile = USDProfile::Get(this);
	for (int32 i = 0; i < Ids.Num(); ++i)
	{
		const bool bChosen = i == At;
		const int32 Best = Profile ? Profile->Record().bestRun(TCHAR_TO_UTF8(*Ids[i])) : 0;
		Edges[i]->SetBrushColor(bChosen ? kRed : FLinearColor(1.f, 1.f, 1.f, 0.12f));
		Faces[i]->SetRenderOpacity(bChosen ? 1.f : kDim);
		SetTextColor(Names[i], bChosen ? kRed : kWhite);
		SetText(Notes[i], Best > 0 ? FString::Printf(TEXT("Best %d of %d"), Best, GauntletRun::kFights) : FString());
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
