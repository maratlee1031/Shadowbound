#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "SDTitlePage.h"
#include "SDStoryPage.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

// Which fighter to play: their names in a row, left and right choose (a chapter for anyone, and the Endless mode)
USTRUCT()
struct FSDHeroRow
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Names;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Notes;
	TArray<FString> Ids;
	int32 At = 0;

	void Step(int32 By) { At = Ids.Num() ? (At + By + Ids.Num()) % Ids.Num() : 0; }
	FString Chosen() const { return Ids.IsValidIndex(At) ? Ids[At] : FString(TEXT("oni")); }
};

// One chapter in the row at the foot of the Story page: a small still of its film, a line under the chosen one, its name
USTRUCT()
struct FSDChapterCard
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UImage> Still;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Line;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Large;   // the still behind the page while it is the chosen one (data/ui/story/<id>.jpg)
};

// The title screen's Story page. A still out of the chosen chapter's film fills the screen; over it the chapter's name,
// a sentence, and Begin or Continue; at the foot all the chapters in a row, those not reached yet black. Left and right
// go from chapter to chapter; "Fights" shows a chapter's fights with their stars, to fight one of them again.
UCLASS()
class USDStoryPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Story"); }
	virtual void OnOpened() override;
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;
	virtual void Update(float DeltaTime, bool bOpen) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	enum class EPart : uint8 { Chapters, Fights, Heroes };

	const sd::story::Chapter* Chapter() const;
	// the first fight of a chapter still to be won, that may be fought now (-1: none, the chapter is done), and the
	// first that may be fought at all
	int32 NextFight(const sd::story::Chapter& C) const;
	int32 FirstFight(const sd::story::Chapter& C) const;
	bool HasWonAny(const sd::story::Chapter& C) const;
	void LoadStills();
	void GoToChapter(int32 To);
	void Refresh();
	void RefreshCards();
	void RefreshFights();
	void Start();

	EPart Part = EPart::Chapters;
	int32 ChapterAt = 0;
	int32 ActionAt = 0;    // 0: Begin / Continue, 1: Fights
	int32 FightAt = 0;
	float Refused = 0.f;   // a locked one was chosen: 1 .. 0
	float Shown = 0.f;     // seconds the still has been there

	static constexpr int32 kFights = 8;   // the most of a chapter
	static constexpr int32 kActions = 2;

	UPROPERTY(Transient)
	TObjectPtr<UImage> StillBefore;
	UPROPERTY(Transient)
	TObjectPtr<UImage> StillNow;   // (over the one before it, coming in)
	UPROPERTY(Transient)
	TArray<FSDChapterCard> Cards;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Number;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> About;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ActionNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ActionBars;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> FightNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> FightStars;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> FightBars;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Rule;
	UPROPERTY(Transient)
	FSDHeroRow Heroes;
};

// The title screen's Endless page: the fighter, its best run, and how the mode goes
UCLASS()
class USDEndlessPage : public USDTitlePage
{
	GENERATED_BODY()

public:
	virtual FString Heading() const override { return TEXT("Endless"); }
	virtual void OnOpened() override { Refresh(); }
	virtual bool OnMenuInput(int32 Player, ESDMenuInput Input) override;

protected:
	virtual void BuildLayout(UCanvasPanel* Root) override;

private:
	void Refresh();

	UPROPERTY(Transient)
	FSDHeroRow Heroes;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Boons;
};
