#pragma once

#include "CoreMinimal.h"
#include "SDFightMenu.h"
#include "SDScreenWidget.h"
#include "SDOnlineDesk.generated.h"

class UBorder;
class UTextBlock;

// What an online match needs over the fight, in place of the pause and result menus: a word while the other computer still
// loads or its buttons are late; the pause (Start), which stops the fight on both and tells the other player who stopped
// it; another match or not after this one, and what went wrong when it can't go on. The room itself is USDOnline's.
UCLASS()
class ASDOnlineDesk : public ASDFightMenu
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	// the match is over
	void ShowResult(const FSDMatchResult& Result);
	// the player's buttons go to the menu, not to the fight
	bool TakesButtons() const { return Mode != EMode::Fight; }
	void Choose(const FString& What);

private:
	// Asking: Start was pressed where the fight can't be stopped (yet); Paused: by this player; Stopped: by the other one;
	// Counting: it goes on in a moment
	enum class EMode : uint8 { Fight, Asking, Paused, Stopped, Counting, Result, Trouble };
	void Show(EMode InMode);
	// who the other one is, for a line on the screen
	FString Rival() const;
	void PauseForTest();
	int32 Shown = -1;   // the second on the screen
	float TestTime = 0.f;
	float LoadsFor = 0.f;

	EMode Mode = EMode::Fight;
	FString Outcome;   // "YOU WIN"
	FString Score;
};

UCLASS()
class USDOnlineDeskWidget : public USDScreenWidget
{
	GENERATED_BODY()

public:
	void Init(ASDOnlineDesk* InDesk) { Desk = InDesk; }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	// (an empty Title: only the notice)
	void Set(const FString& InTitle, const FString& InNote, const TArray<TPair<FString, FString>>& InChoices);
	void Say(const FString& Notice);
	void SetTitle(const FString& InTitle);
	void SetNote(const FString& InNote);

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	TWeakObjectPtr<ASDOnlineDesk> Desk;
	TArray<TPair<FString, FString>> Whats;   // what it does, the words
	int32 Choice = 0;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Veil;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Line;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Note;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Notice;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Choices;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Bars;
};
