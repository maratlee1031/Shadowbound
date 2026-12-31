#include "SDFightHUDWidget.h"

#include "Misc/App.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "SDAnnouncer.h"
#include "SDComboCounter.h"
#include "SDHealthBar.h"
#include "SDMeterBar.h"
#include "SDPortrait.h"
#include "SDPowerMarks.h"
#include "SDTrialSign.h"
#include "SDSubtitle.h"
#include "SDRoundClock.h"

namespace
{
	constexpr float kEdge = 40.f;        // from the screen's sides to the bars
	constexpr float kBarWidth = 850.f;   // each health bar (the clock fills the gap between them)
	constexpr float kTop = 48.f;         // the bars' top; the clock's ring is centred on them
	constexpr float kPortrait = 72.f;    // the portraits, across
	constexpr float kSlideIn = 0.5f;     // seconds the bars take to slide in at a round's start
}

template <class T>
T* USDFightHUDWidget::AddPart(int32 PartSide, const FVector2D& Anchor, const FVector2D& Offset, const FVector2D& Size, const FVector2D& Align)
{
	T* Part = CreateWidget<T>(this, T::StaticClass());
	Part->SetSide(PartSide);
	UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Part);
	Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
	Slot->SetAlignment(Align);
	Slot->SetPosition(Offset);
	Slot->SetSize(Size);
	Parts.Add(Part);
	return Part;
}

TSharedRef<SWidget> USDFightHUDWidget::RebuildWidget()
{
	// a widget made in C++ has an empty tree: build it the first time it is shown
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		for (int32 s = 0; s < 2; ++s)
		{
			const bool bLeft = s == 0;
			const FVector2D Top(bLeft ? 0.f : 1.f, 0.f);
			const FVector2D Bottom(bLeft ? 0.f : 1.f, 1.f);
			const float Out = bLeft ? kEdge : -kEdge;
			Health[s] = AddPart<USDHealthBar>(s, Top, FVector2D(Out, kTop), FVector2D(kBarWidth, 70.f), FVector2D(bLeft ? 0.f : 1.f, 0.f));
			// the face under the bar's outer end, the name after it
			Portrait[s] = AddPart<USDPortrait>(s, Top, FVector2D(Out, kTop + 30.f), FVector2D(kPortrait, kPortrait), FVector2D(bLeft ? 0.f : 1.f, 0.f));
			Health[s]->SetNameInset(kPortrait + 4.f);
			// its powers under the name
			Marks[s] = AddPart<USDPowerMarks>(s, Top, FVector2D(Out, kTop + 30.f + kPortrait + 12.f), FVector2D(kBarWidth, 32.f), FVector2D(bLeft ? 0.f : 1.f, 0.f));
			// the meters along the bottom
			Meter[s] = AddPart<USDMeterBar>(s, Bottom, FVector2D(Out, -30.f), FVector2D(520.f, 50.f), FVector2D(bLeft ? 0.f : 1.f, 1.f));
			Combo[s] = AddPart<USDComboCounter>(s, Top, FVector2D(bLeft ? 60.f : -60.f, 190.f), FVector2D(460.f, 200.f), FVector2D(bLeft ? 0.f : 1.f, 0.f));
		}
		Clock = AddPart<USDRoundClock>(0, FVector2D(0.5f, 0.f), FVector2D(0.f, kTop + 11.f - 48.f) /* the ring's middle on the bars' */, FVector2D(1920.f - 2.f * (kEdge + kBarWidth), 130.f), FVector2D(0.5f, 0.f));
		Trial = CreateWidget<USDTrialSign>(this, USDTrialSign::StaticClass());
		UCanvasPanelSlot* TrialSlot = Root->AddChildToCanvas(Trial);
		TrialSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		TrialSlot->SetOffsets(FMargin(0.f));
		Parts.Add(Trial);
		Announcer = CreateWidget<USDAnnouncer>(this, USDAnnouncer::StaticClass());
		UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Announcer);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
		Parts.Add(Announcer);
		Subtitle = AddPart<USDSubtitle>(0, FVector2D(0.5f, 1.f), FVector2D(0.f, -46.f), FVector2D(1600.f, 110.f), FVector2D(0.5f, 1.f));
	}
	return Super::RebuildWidget();
}

void USDFightHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	IntroTime = 0.f;
	if (ISDFightHost* Host = ISDFightHost::Get(this))
	{
		Host->AddFightObserver(this);
		bWatching = true;
	}
}

void USDFightHUDWidget::NativeDestruct()
{
	// the host keeps a plain pointer to its observers: sign off before going away
	if (bWatching)
	{
		if (ISDFightHost* Host = ISDFightHost::Get(this))
		{
			Host->RemoveFightObserver(this);
		}
		bWatching = false;
	}
	Super::NativeDestruct();
}

void USDFightHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
#if !UE_BUILD_SHIPPING
	if (FApp::IsBenchmarking())   // (a filmed run: by its pictures' clock, or the words are gone long before they are in the game)
	{
		InDeltaTime = float(FApp::GetDeltaTime());
	}
#endif
	if (const ISDFightHost* Host = ISDFightHost::Get(this))
	{
		const FSDFightStatus S = Host->GetFightStatus();
		for (int32 s = 0; s < 2; ++s)
		{
			Health[s]->Show(S.Fighters[s]);
			Meter[s]->Show(S.Fighters[s]);
			Marks[s]->Show(S.Fighters[s]);
			Portrait[s]->SetDazed(S.Fighters[s].bDazed);
		}
		Trial->Show(S.Trial, FVector2D(-kEdge, kTop + 30.f + kPortrait + 12.f));
	}
	// at a round's start the bars, faces and meters slide in from their sides and the clock drops in
	IntroTime += InDeltaTime;
	const float T = FMath::Clamp(IntroTime / kSlideIn, 0.f, 1.f);
	const float Away = 1.f - (1.f - FMath::Pow(1.f - T, 3.f));   // 1 at the start, eased to 0
	for (int32 s = 0; s < 2; ++s)
	{
		const FVector2D Off((s == 0 ? -1.f : 1.f) * 560.f * Away, 0.f);
		Health[s]->SetRenderTranslation(Off);
		Portrait[s]->SetRenderTranslation(Off);
		Marks[s]->SetRenderTranslation(Off);
		Meter[s]->SetRenderTranslation(Off);
	}
	Clock->SetRenderTranslation(FVector2D(0.f, -170.f * Away));
	// while a call stands across the picture (ROUND, FIGHT, FINISH HIM) the bars, faces, meters and clock step aside (MK11)
	Cover = FMath::FInterpTo(Cover, bStepAside || (Announcer && Announcer->IsSaying()) ? 1.f : 0.f, InDeltaTime, 12.f);
	for (int32 s = 0; s < 2; ++s)
	{
		Health[s]->SetShown(1.f - Cover);
		Portrait[s]->SetShown(1.f - Cover);
		Marks[s]->SetShown(1.f - Cover);
		Meter[s]->SetShown(1.f - Cover);
	}
	Clock->SetShown(1.f - Cover);
	Trial->SetShown(1.f - Cover);
	for (USDHudPart* Part : Parts)
	{
		Part->Advance(InDeltaTime);
	}
}

void USDFightHUDWidget::SetClock(int32 Seconds, int32 Total)
{
	if (Clock)
	{
		Clock->SetSeconds(Seconds, Total);
	}
}

void USDFightHUDWidget::SetRounds(int32 Won0, int32 Won1, int32 ToWin)
{
	if (Clock)
	{
		Clock->SetRounds(Won0, Won1, ToWin);
	}
}

void USDFightHUDWidget::Announce(const FSDAnnouncement& Call)
{
	if (Announcer)
	{
		Announcer->Say(Call);
	}
}

void USDFightHUDWidget::Hush()
{
	if (Announcer)
	{
		Announcer->Clear();
	}
}

void USDFightHUDWidget::ShowBars(bool bShow)
{
	for (USDHudPart* Part : Parts)
	{
		if (Part && Part != Announcer && Part != Subtitle)
		{
			Part->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		}
	}
}

void USDFightHUDWidget::SetPortraits(UTexture* Left, UTexture* Right)
{
	if (Portrait[0])
	{
		Portrait[0]->SetPicture(Left);
		Portrait[1]->SetPicture(Right);
	}
}

void USDFightHUDWidget::OnRoundStarted(const FSDFightStatus& Status)
{
	IntroTime = 0.f;
	for (int32 s = 0; s < 2; ++s)
	{
		if (Combo[s])
		{
			Combo[s]->Clear();
		}
	}
}

void USDFightHUDWidget::OnFightEvent(const FSDFightEvent& E, const FSDFightStatus& Status)
{
	if (!Combo[0] || E.Attacker < 0 || E.Attacker > 1)
	{
		return;
	}
	if (E.bPerfect || E.Type == ESDFightEventType::ThrowEscape)   // the defender's doing: on its side
	{
		Combo[1 - E.Attacker]->Call(E.bPerfect ? TEXT("PERFECT BLOCK") : TEXT("THROW ESCAPE"));
	}
	const bool bBlow = E.Type == ESDFightEventType::Hit || E.Type == ESDFightEventType::Launch
		|| E.Type == ESDFightEventType::Knockdown;
	if (!bBlow)
	{
		return;
	}
	USDComboCounter* C = Combo[E.Attacker];
	if (E.bCounter || E.bPunish)
	{
		C->Call(E.bCounter ? TEXT("KOUNTER") : TEXT("PUNISH"));
	}
	if (E.Combo >= 2)
	{
		C->Hit(E.Combo, Status.Fighters[E.Attacker].ComboDamage);
	}
}
