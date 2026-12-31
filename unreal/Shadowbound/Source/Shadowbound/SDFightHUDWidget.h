#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SDFightInterfaces.h"
#include "SDFightHUDWidget.generated.h"

class UCanvasPanel;
class USDAnnouncer;
struct FSDAnnouncement;
class USDComboCounter;
class USDHealthBar;
class USDHudPart;
class USDMeterBar;
class USDPowerMarks;
class USDTrialSign;
class USDPortrait;
class UTexture;
class USDRoundClock;
class USDSubtitle;

// The fight HUD: both health bars and names across the top, the clock and round marks between them,
// the meters in the bottom corners, each side's combo counter, and the announcer's words in the middle.
// It watches the fight (ISDFightObserver): every frame it reads the fight's status for the bars, and
// it is told of each blow for the combo counters. The rounds (clock, marks, the words) are set by
// the round manager through SetClock, SetRounds and Announce.
// Positions are in a 1920 x 1080 frame; UMG scales them to the window.
UCLASS()
class USDFightHUDWidget : public UUserWidget, public ISDFightObserver
{
	GENERATED_BODY()

public:
	// seconds left of a round of Total seconds (-1: no clock)
	void SetClock(int32 Seconds, int32 Total = 0);
	void SetRounds(int32 Won0, int32 Won1, int32 ToWin);
	// the fighters' faces beside their names (from USDPortraitStudio)
	void SetPortraits(UTexture* Left, UTexture* Right);
	void Announce(const FSDAnnouncement& Call);
	void Hush();   // the call gone at once
	// the bars, faces, meters and clock fade out while a call is up (and back when it has gone)
	void StepAside(bool bAside) { bStepAside = bAside; }
	bool AreBarsShown() const { return Cover < 0.05f; }
	// the bars, faces, meters, combo counters and clock shown or not (the announcer always is): gone for the
	// winner's shot at the match's end, as in MK1
	void ShowBars(bool bShow);

	// ISDFightObserver
	virtual void OnRoundStarted(const FSDFightStatus& Status) override;
	virtual void OnFightEvent(const FSDFightEvent& Event, const FSDFightStatus& Status) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	// a part in the root panel: Anchor is the screen point it hangs from (0..1 each way), Offset the
	// pixels from there to its Align point (0, 0 its top left; 1, 0 its top right)
	template <class T>
	T* AddPart(int32 PartSide, const FVector2D& Anchor, const FVector2D& Offset, const FVector2D& Size, const FVector2D& Align);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USDHudPart>> Parts;
	UPROPERTY(Transient)
	TObjectPtr<USDHealthBar> Health[2];
	UPROPERTY(Transient)
	TObjectPtr<USDMeterBar> Meter[2];
	UPROPERTY(Transient)
	TObjectPtr<USDPortrait> Portrait[2];
	UPROPERTY(Transient)
	TObjectPtr<USDPowerMarks> Marks[2];
	UPROPERTY(Transient)
	TObjectPtr<USDTrialSign> Trial;
	UPROPERTY(Transient)
	TObjectPtr<USDComboCounter> Combo[2];
	UPROPERTY(Transient)
	TObjectPtr<USDRoundClock> Clock;
	bool bStepAside = false;   // asked to by the round manager (a call of its own does it too)
	float Cover = 0.f;   // how far the call across the picture has hidden the bars (0 .. 1)
	UPROPERTY(Transient)
	TObjectPtr<USDAnnouncer> Announcer;
	UPROPERTY(Transient)
	TObjectPtr<USDSubtitle> Subtitle;   // what is said, at the foot
	float IntroTime = 0.f;   // seconds since the round started: the bars slide in from the sides meanwhile
	bool bWatching = false;
};
