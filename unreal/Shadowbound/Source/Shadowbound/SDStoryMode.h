#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDStoryMode.generated.h"

// What came of a story or Endless fight, for the screen after it
struct FSDSoloOutcome
{
	bool bWon = false;
	uint32 Stars = 0;          // story: a bit for each goal met now ...
	uint32 NewStars = 0;       // ... and those never met before
	TArray<FString> Goals;     // the goals in words, with how far a counted one got
	bool bChapterDone = false; // the chapter's last fight is behind one
	bool bStoryDone = false;   // the last fight of the way that was taken
	bool bGoOn = false;        // story: on to the next fight at once, without a screen in between
	bool bNewBest = false;     // Endless: more wins than ever with this fighter
	int32 Wins = 0;            // Endless: fights won in this run
};

// Playing alone (the Story and Endless modes): the story itself, what the player has done in it (saved in the game's own
// Saved folder), the fight being played and what it changes. The menus choose a fight here, the fight GameMode asks it for
// each side's terms and the computer's skill, and the screen after the fight asks it what came of it. What the rules are
// is the core's (src/story); this only holds them for the length of the game.
UCLASS()
class USDStoryMode : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static USDStoryMode* Get(const UObject* WorldContext);

	const sd::story::StoryBook& Book() const { return *Story; }
	const sd::story::StoryProgress& Progress() const { return *Done; }
	int32 Stars() const { return Done->stars(); }

	// going to a fight (each opens the fight's map)
	void StartFight(const FString& FightId, const FString& Hero);
	void StartEndless(const FString& Hero);
	void Again();                     // the same fight once more (Endless: a new run)
	bool HasNext() const;             // story: another fight of the chapter is open after this one
	void Next();
	void TakeBoon(int32 Offer);       // Endless: one of the three, and on to the next rival
	// testing: -sdstory=shura_1 or shura_1,oni (Endless: endless,oni) as the fight's map is opened by itself
	void ReadCommandLine();

	// ---- during the fight (IsOn: the match being played is one of these)
	bool IsOn() const;
	bool IsEndless() const { return IsOn() && Run.IsValid(); }
	const sd::story::StoryFight* Fight() const;       // the story's fight (nullptr: Endless)
	const sd::story::EndlessRun* Endless() const { return Run.Get(); }
	const FString& Hero() const { return HeroId; }
	sd::fight::FightTerms TermsOf(int32 Side) const;
	double Skill() const;
	bool IsLost() const { return Fight() && Fight()->lost; }            // it cannot be won
	bool IsOwed() const { return bOwed; }             // ... and it was: only the film after it is still to be seen
	bool IsScene() const { return Fight() && Fight()->rival.empty(); }   // nobody to fight: only its film
	bool SkipsFilm() const { return bAgain; }         // fought again: the film before it has just been seen
	bool OffersHelp() const;                          // the King has something to say first
	void TakeHelp();
	bool IsParting() const;                           // the way to the end is chosen after it
	void TakeWay(int32 Answer);
	int32 Stains() const;                             // how many parts of Shura's body are black by now
	int32 Marks() const;                              // ... from the morning after the heir's death on
	// the films of these that are to be seen: one that ends in ? only by those who took the King's help in this fight (in
	// one without an offer: ever)
	FString FilmsOf(const std::string& Films) const;
	FString Music() const;                            // what plays in this fight (a name of data/sounds.json; empty: its stage's)
	bool IsShadow() const;                            // the rival is a shadow
	bool IsHeroShadow() const;                        // ... or the one who is played
	bool IsKing() const;                              // ... and the King itself
	FString RivalName(const FString& Usual) const;    // as the bars say it
	FString HeroName(const FString& Usual) const;
	void BeginRound(sd::fight::Fight& InFight);
	void EndRound(int32 Winner);
	const FSDSoloOutcome& FinishMatch(bool bWon);     // counts the stars, saves
	const FSDSoloOutcome& Outcome() const { return Last; }

private:
	void Open(const FString& Rival, const FString& Stage, int32 Rounds, int32 Seconds);
	bool bHere = false;   // (the map is open already)
	void OpenEndless();
	void Save() const;
	static FString SavePath();

	TSharedPtr<sd::story::StoryBook> Story;
	TSharedPtr<sd::story::StoryProgress> Done;
	TSharedPtr<sd::story::EndlessRun> Run;            // an Endless run (else a story fight)
	TSharedPtr<sd::story::MatchTally> Tally;
	FString FightId;
	FString HeroId = TEXT("oni");
	bool bAgain = false;
	bool bOwed = false;
	FSDSoloOutcome Last;
};
