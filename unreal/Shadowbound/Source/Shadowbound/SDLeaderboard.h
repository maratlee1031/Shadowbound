#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDLeaderboard.generated.h"

// The leaderboard everyone who has the game is on (sd::story::Board has its rules). The lines lie in the players' database
// (USDDatabase); with none, only the player's own line is on it. What is sent is what a line shows: the name they gave
// themselves and their numbers.
UCLASS()
class USDLeaderboard : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	enum class EState : uint8 { Off, Asking, Ready, Failed };   // (Off: no address)

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static USDLeaderboard* Get(const UObject* WorldContext);

	// the player's line as it is now, on the board here, and sent
	void Send();
	// everyone's, asked for again (not more often than every kAgain seconds)
	void Ask();
	const sd::story::Board& Lines() const { return Board; }
	const std::string& Mine() const;
	EState State() const { return Now; }

private:
	void PutMine();
	void Hear(const std::string* Text);

	sd::story::Board Board;
	EState Now = EState::Off;
	double Asked = -1000.0;
	static constexpr double kAgain = 20.0;
	static constexpr int32 kShown = 100;   // lines asked for
};
