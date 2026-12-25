#pragma once

#include "CoreMinimal.h"
#include "SDFightMenu.h"
#include "SDScreenWidget.h"
#include "SDOnlineDesk.generated.h"

class UBorder;
class UTextBlock;

// What an online match needs over the fight, in place of the pause and result menus: a word when the other one's buttons
// are late, Start to leave (nothing stops meanwhile: the other one plays on), another match or not after this one, and what
// went wrong when it can't go on. The room itself is USDOnline's.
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
	enum class EMode : uint8 { Fight, Asking, Result, Trouble };
	void Show(EMode InMode);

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
