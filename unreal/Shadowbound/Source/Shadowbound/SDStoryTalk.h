#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDScreenWidget.h"
#include "SDStoryTalk.generated.h"

class ISDFightHost;
class UBorder;
class UTextBlock;

// Something to show one after another: a line somebody says, or the card before a fight
struct FSDTalkBeat
{
	int32 Who = -1;            // 0 the left fighter, 1 the right one, -1 the voice (on black)
	FString Name, Text;
	// the card: the fight's title, its rule and its goals
	bool bCard = false;
	TArray<FString> Goals;
	uint32 Met = 0;            // the goals met before
};

// The talk before and after a story fight. Who speaks stands alone on its own side of the picture, head and chest (the
// winner's shot, ISDFightHost::PlayWinShot), its words on the other side, coming letter by letter; the voice speaks on
// black. Last comes the card with the fight's rule and goals. Confirm: the whole line at once, then the next one;
// back: past all the talk, to the card.
UCLASS()
class USDStoryTalk : public USDScreenWidget
{
	GENERATED_BODY()

public:
	// shows the beats over the fight; Host may be nullptr (no picture behind: everything on black)
	static USDStoryTalk* Show(APlayerController* Owner, ISDFightHost* Host, const TArray<FSDTalkBeat>& Beats);
	bool IsDone() const { return Beat >= Beats.Num(); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	void Close();

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	void Go(int32 To);
	float WordsFor() const;   // seconds the line takes to come

	ISDFightHost* Host = nullptr;
	TArray<FSDTalkBeat> Beats;
	int32 Beat = 0;
	int32 Pictured = -2;      // who the picture is on
	float Time = 0.f;
	sd::story::Speech Speech;   // (the line, as the speaker's face says it)

	static constexpr float kLetters = 42.f;   // a second
	static constexpr float kStay = 3.2f;      // a line goes on by itself this long after it has come (a long one longer)
	static constexpr int32 kGoals = 3;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Black;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Rule;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Words;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Stars;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> GoalLines;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Hint;
};
