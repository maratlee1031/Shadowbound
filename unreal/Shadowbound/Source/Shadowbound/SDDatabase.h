#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDDatabase.generated.h"

// What the players of all computers share: a Firebase Realtime Database, whose address is in data/online.json ("database").
// Nobody signs in. This computer makes up three things once: the id of its line on the leaderboard, the player's friend code,
// and a key, which nobody ever sees. Whatever is written goes out in one piece with "own/<id>": the key and the server's own
// time. The database's rules (docs/firebase_rules.json) let nobody read those, and take the rest only when the key is the one
// that id began with.
UCLASS()
class USDDatabase : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static USDDatabase* Get(const UObject* WorldContext);

	bool IsThere() const { return !Address.IsEmpty(); }
	const std::string& Id() const { return Line; }
	const std::string& Code() const { return Friend; }

	// Parts: the paths and what each is to be ("\"board/x\": {..}, .."), written as As (the id, or the code)
	void Write(const std::string& As, const std::string& Parts, TFunction<void(bool)> Done = nullptr);
	// what is at Path ("null": nothing); nullptr: it can't be had
	void Read(const FString& Path, TFunction<void(const std::string*)> Done);
	// the server's clock, in seconds (this computer's until it has been heard of)
	double Now() const;

private:
	FString Address;
	std::string Line, Friend, Key;
	double Ahead = 0.0;   // the server's clock before this computer's
};
