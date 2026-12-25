#include "SDStoryTalk.h"

#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFightInterfaces.h"
#include "SDTitlePage.h"

using namespace SDTitleLook;

namespace
{
	constexpr double kWide = 760.0;      // a line's width
	constexpr double kSideX = 1050.0;    // the words' left edge when they stand on the right ...
	constexpr double kOtherX = 150.0;    // ... and on the left
	constexpr double kLineY = 500.0;

	void MoveTo(UWidget* Widget, double X, double Y)
	{
		if (UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			Slot->SetPosition(FVector2D(X, Y));
		}
	}
}

USDStoryTalk* USDStoryTalk::Show(APlayerController* Owner, ISDFightHost* InHost, const TArray<FSDTalkBeat>& InBeats)
{
	USDStoryTalk* Talk = Owner ? CreateWidget<USDStoryTalk>(Owner, StaticClass()) : nullptr;
	if (Talk)
	{
		Talk->Host = InHost;
		Talk->Beats = InBeats;
		Talk->AddToViewport(45);
		Talk->Go(0);
	}
	return Talk;
}

void USDStoryTalk::BuildLayout(UCanvasPanel* Root)
{
	Black = AddBox(Root, FLinearColor::Black, FVector2D(0.5, 0.5), FVector2D::ZeroVector, FVector2D(4000.0, 2400.0));
	Name = AddText(Root, TEXT(""), MenuFont(22, true, 300), kGrey, kTopLeft, FVector2D(kSideX, kLineY - 70.0), kTopLeft);
	Rule = AddBox(Root, kRed, kTopLeft, FVector2D(kSideX, kLineY - 24.0), FVector2D(54.0, 3.0), kTopLeft);
	Words = AddText(Root, TEXT(""), MenuFont(38, false, 10), kWhite, kTopLeft, FVector2D(kSideX, kLineY), kTopLeft);
	Words->SetWrapTextAt(float(kWide));
	Words->SetLineHeightPercentage(1.15f);
	for (int32 i = 0; i < kGoals; ++i)
	{
		const double Y = kLineY + 190.0 + i * 50.0;
		Stars.Add(AddText(Root, TEXT("\xE734"), IconFont(22), kGrey, kTopLeft, FVector2D(kOtherX + 14.0, Y)));
		GoalLines.Add(AddText(Root, TEXT(""), MenuFont(26, true), kWhite, kTopLeft, FVector2D(kOtherX + 48.0, Y), kLeft));
	}
	Hint = AddHint(AddText(Root, TEXT(""), MenuFont(17, false, 40), kGrey, FVector2D(1.0, 1.0), FVector2D(-80.0, -36.0), FVector2D(1.0, 0.5)),
		TEXT("{A}   NEXT          {B}   SKIP"));
}

float USDStoryTalk::WordsFor() const
{
	return Beats[Beat].bCard ? 0.f : Beats[Beat].Text.Len() / kLetters;
}

void USDStoryTalk::Go(int32 To)
{
	BuildNow();
	if (Host && Pictured >= 0)
	{
		Host->SetFace(Pictured, {});
	}
	Beat = To;
	Time = 0.f;
	if (IsDone())
	{
		return;
	}
	const FSDTalkBeat& B = Beats[Beat];
	// a cut to who speaks; the card keeps the picture it finds
	if (Host && B.Who >= 0 && B.Who != Pictured)
	{
		Host->PlayWinShot(B.Who);
		Pictured = B.Who;
	}
	Speech = sd::story::Speech(B.bCard || B.Who < 0 ? "" : TCHAR_TO_UTF8(*B.Text));
	const bool bBlack = B.Who < 0 || !Host;
	Black->SetRenderOpacity(bBlack ? 1.f : 0.f);
	const double X = B.bCard || B.Who == 1 ? kOtherX : B.Who == 0 ? kSideX : 960.0 - kWide / 2;
	const double Y = B.bCard ? 330.0 : kLineY;
	MoveTo(Name, X, Y - 70.0);
	MoveTo(Rule, X, Y - 24.0);
	MoveTo(Words, X, Y);
	SetText(Name, B.Name.ToUpper());
	Name->SetFont(MenuFont(B.bCard ? 30 : 22, true, B.bCard ? 200 : 300));
	SetTextColor(Name, B.bCard ? kWhite : kGrey);
	Rule->SetRenderOpacity(B.Name.IsEmpty() ? 0.f : 1.f);
	SetText(Words, B.bCard ? B.Text : FString());
	for (int32 i = 0; i < kGoals; ++i)
	{
		const bool bThere = B.bCard && B.Goals.IsValidIndex(i);
		SetText(GoalLines[i], bThere ? B.Goals[i] : FString());
		SetText(Stars[i], !bThere ? FString() : (B.Met >> i & 1) ? FString(TEXT("\xE735")) : FString(TEXT("\xE734")));
		SetTextColor(Stars[i], (B.Met >> i & 1) ? kRed : kGrey);
	}
}

void USDStoryTalk::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	if (IsDone())
	{
		return;
	}
	Time += DeltaTime;
	const FSDTalkBeat& B = Beats[Beat];
	if (Host && B.Who >= 0)
	{
		Host->SetFace(B.Who, Speech.at(Time));
	}
	if (!B.bCard)
	{
		SetText(Words, B.Text.Left(FMath::CeilToInt(Time * kLetters)));
		if (Time > WordsFor() + kStay + B.Text.Len() * 0.018f)
		{
			Go(Beat + 1);
		}
	}
	else if (Time > 3.f && FParse::Param(FCommandLine::Get(), TEXT("sdautotalk")))   // (testing: a filmed run presses nothing)
	{
		Go(Beat + 1);
	}
}

bool USDStoryTalk::OnMenuInput(int32 Player, ESDMenuInput Input)
{
	if (IsDone() || Time < 0.12f)   // (one press, one line)
	{
		return true;
	}
	if (Input == ESDMenuInput::Confirm)
	{
		if (Time < WordsFor())
		{
			Time = WordsFor();
		}
		else
		{
			Go(Beat + 1);
		}
		return true;
	}
	if (Input == ESDMenuInput::Back)
	{
		const int32 Card = Beats.IndexOfByPredicate([](const FSDTalkBeat& B) { return B.bCard; });
		Go(Card > Beat ? Card : Beats.Num());
		return true;
	}
	return false;
}

void USDStoryTalk::Close()
{
	RemoveFromParent();
}
