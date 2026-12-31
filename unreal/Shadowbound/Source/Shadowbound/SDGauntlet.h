#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDGauntlet.generated.h"

// The duels: one fighter against each of the others, in any order, every rival with a rule of its own (sd::fight::Trial)
// and a power for whoever beats it. It holds the run (sd::story::DuelsRun has its rules) between its fights: the title
// screen begins it, the fight GameMode asks it for the rule, the powers and the computer's skill, and the screen after each
// fight what comes next.
UCLASS()
class USDGauntlet : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static USDGauntlet* Get(const UObject* WorldContext);

	// a new run, its first fight at once
	void Start(const FString& Hero);
	void Again() { Start(HeroId); }
	void Fight(const std::string& Rival);        // the next duel (or the last one once more)
	void Swap(int32 Hand) { if (Now) Now->swap(Hand); }
	// testing: -sdgauntlet=monk[,oni] as the fight's map is opened by itself (that rival; -sdlost=N: lost to it so often)
	void ReadCommandLine();

	// ---- during a fight (IsOn: the match being played is one of the run's)
	bool IsOn() const;
	const sd::story::DuelsRun* Run() const { return Now.Get(); }
	double Skill() const { return Now->skill(); }
	void BeginRound(sd::fight::Fight& Fight) const;
	// after it: the health carried on, the prizes laid out
	void FinishMatch(bool bWon, const sd::fight::Fight& Fight);
	bool HasWon() const { return bWon; }

	// what cost the last fight ("": it was won, or there is nothing to say)
	const FString& Why() const { return WhyLost; }
	// what the fight stands still for a moment for, so that it can be read: 1, or less (slow motion). Once a frame
	double Pace(sd::fight::Fight& Fight, float DeltaSeconds);

	// "THUNDER II"
	static FString NameOf(const std::string& Power, int32 Level);
	// what that level of it does (or adds)
	static FString TextOf(const std::string& Power, int32 Level);

private:
	void Open();

	TSharedPtr<sd::story::DuelsRun> Now;
	FString HeroId = TEXT("oni");
	bool bWon = false;
	bool bHere = false;   // (the map is open already)
	FString WhyLost;
	TSet<FString> Taught;       // rivals whose answer the player has given once
	float Slow = 0.f;           // s of slow motion left
	int32 Wrongs = 0;           // as Pace last saw them
};
