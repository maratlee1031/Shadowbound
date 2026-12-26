#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "SDCoreIncludes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDFriends.generated.h"

// The player's friends (sd::story::Friends has the rules), over every change of map. In the database (USDDatabase):
//   people/<code>        a player's line, when their game was last running, the online room they wait in
//   links/<code>/<from>  <from> has added <code>: their name. Two who are in each other's are friends
UCLASS()
class USDFriends : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	enum class EState : uint8 { Off, Asking, Ready, Failed };   // (Off: no database)

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	static USDFriends* Get(const UObject* WorldContext);

	std::vector<sd::story::Friend> Shown() const;
	int32 Asking() const { return List.asking(); }   // how many wait for this player's answer
	double Clock() const;                            // the one Friend::seen goes by
	EState State() const { return Now; }

	bool Add(const FString& Typed);   // false: not a code, or there already
	void Remove(const std::string& Code);
	// the Friends page is open: everybody is asked about, and often
	void Watch(bool bOn);

private:
	bool Tick(float DeltaSeconds);
	void SayHere();
	void AskWho();
	void AskHow();
	void TellThem();
	void Save() const;

	sd::story::Friends List;
	std::vector<std::string> Untold;   // whom the database doesn't have yet as added by this player
	FTSTicker::FDelegateHandle Ticker;
	EState Now = EState::Off;
	bool bWatched = false;
	FString Room, SaidRoom;
	double Said = -1000.0, Asked = -1000.0, Told = -1000.0;
};
