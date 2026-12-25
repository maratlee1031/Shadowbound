#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDGauntlet.generated.h"

// The gauntlet: one rival after another, each with a power that the one who beats it may take. It holds the run
// (sd::story::GauntletRun has its rules) between its fights: the title screen begins it, the fight GameMode asks it for
// both sides' terms, powers and the computer's skill, and the screen after each fight what there is to take.
UCLASS()
class USDGauntlet : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static USDGauntlet* Get(const UObject* WorldContext);

	// a new run, its first fight at once
	void Start(const FString& Hero);
	void Again() { Start(HeroId); }
	void Take(int32 Prize);   // what the win gives, and on to the next rival
	// testing: -sdgauntlet=oni as the fight's map is opened by itself (-sdseed=N the run, -sdgauntletat=N so many fights on)
	void ReadCommandLine();

	// ---- during a fight (IsOn: the match being played is one of the run's)
	bool IsOn() const;
	const sd::story::GauntletRun* Run() const { return Now.Get(); }
	double Skill() const { return Now->next().skill; }
	void BeginRound(sd::fight::Fight& Fight) const;
	// after it: the health carried on, the prizes laid out
	void FinishMatch(bool bWon, const sd::fight::Fight& Fight);
	bool HasWon() const { return bWon; }

	// "THUNDER II"
	static FString NameOf(const std::string& Power, int32 Level);
	// what that level of it does (or adds)
	static FString TextOf(const std::string& Power, int32 Level);

private:
	void Open();

	TSharedPtr<sd::story::GauntletRun> Now;
	FString HeroId = TEXT("oni");
	bool bWon = false;
	bool bHere = false;   // (the map is open already)
};
