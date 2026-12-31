#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "SDCoreIncludes.h"
#include "SDRoomLine.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SDOnline.generated.h"

// Playing online: the room this player is in, from its code to the last match, over every change of map. The title screen's
// Online page makes and joins rooms here, the fight GameMode gets both players' buttons from here, the screen after the
// match asks for another one. What the two computers say to each other is the core's (src/net: Session, Lockstep); how the
// packets get there is FSDRoomLine's.
UCLASS()
class USDOnline : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	static USDOnline* Get(const UObject* WorldContext);

	void CreateRoom();
	bool JoinRoom(const FString& Typed);   // false: not a code
	void Leave();

	enum class EState : uint8 { Off, Looking, Room, Match, Broken };
	EState State() const;
	// somebody else is in the room, and all is well (testing, -sdonline: or will be in a moment)
	bool HasRoom() const { const EState S = State(); return S == EState::Room || S == EState::Match || (bAuto && S == EState::Looking); }
	const FString& Code() const { return RoomCode; }
	bool IsHost() const { return bHost; }
	// what goes on, in words, for the page (looking, why it broke)
	FString Words() const;
	int32 PingMs() const { return Talk ? FMath::RoundToInt(Talk->ping() * 1000.0) : 0; }

	// in the room: this player's choice (the stage, the rounds: the host's) and the other one's. Once ready, it stands
	sd::net::LobbyState* Mine() { return Talk.Get() ? &Talk->mine() : nullptr; }
	const sd::net::LobbyState* Mine() const { return Talk.Get() ? &Talk->mine() : nullptr; }
	const sd::net::LobbyState* Theirs() const { return Talk.Get() ? &Talk->theirs() : nullptr; }
	// what the two votes make
	sd::net::Session::Voted Voted() const { return Talk ? Talk->voted() : sd::net::Session::Voted(); }
	int32 Choosing() const { return Talk ? Talk->choosing() : 0; }
	void SetReady();
	void ChooseAgain();                // back to the fighters

	// ---- in a match (the fight GameMode)
	bool InMatch() const { return bInMatch; }
	int32 Self() const { return bHost ? 0 : 1; }
	void BeginRound();                 // this player's buttons count from now
	void EndRound() { bInRound = false; }
	bool InRound() const { return bInRound; }
	// ---- both at the same moment (sd::net::Session: reach, skip). Not online: always true
	// this computer has come to that place in the match; true once the other one has too
	static bool Together(const UObject* WorldContext, int32 Gate);
	// this player has seen enough of what comes after that place; true once both have (Not online: at once)
	static bool SkipTogether(const UObject* WorldContext, int32 Gate, bool bPressed);
	bool OtherLoads() const { return bInMatch && Talk && Talk->otherLoads(); }
	bool OtherWantsSkip() const { return bInMatch && Talk && AtGate > 0 && Talk->wantsSkip(AtGate) && !Talk->skipped(AtGate); }

	// ---- a pause: the fight stops for both on the same frame, as soon as a round is being fought
	void AskPause(bool bAsk) { bWantsPause = bAsk; }
	bool WantsPause() const { return bWantsPause; }
	int32 PausesLeft() const { return Talk ? Talk->pausesLeft(Talk->self()) : 0; }
	int32 PausedBy() const { return bInRound && Talk ? Talk->pausedBy() : -1; }
	void Resume() { if (Talk) Talk->resume(); }
	double PauseLeft() const { return Talk ? Talk->pauseLeft(FPlatformTime::Seconds()) : 0.0; }
	double GoesOnIn() const { return Talk ? Talk->goesOnIn(FPlatformTime::Seconds()) : -1.0; }

	// this player's buttons in; both players' out, if the other one's are here (Out: left, right)
	bool Step(TFunctionRef<sd::fight::FrameInput()> Buttons, sd::fight::FrameInput (&Out)[2]);
	bool OtherHere() const { return Talk && Talk->steps().heard(); }
	void Stands(const sd::fight::Fight& Fight);
	double Pace() const { return bInRound && Talk ? Talk->pace() : 1.0; }
	double WaitingFor() const { return WaitedSince > 0.0 ? FPlatformTime::Seconds() - WaitedSince : 0.0; }
	// the match cannot go on (the words why); empty: all is well
	FString Trouble() const;
	void MatchOver();                  // back in the room, both to say whether they want another one

	// testing: -sdonline=host,ABC234,hero or join,ABC234,hero plays by itself (-sdnetbot: the computer plays for this player)
	bool IsBot() const { return bBot; }

private:
	void Open(const FString& InCode, bool bInHost);
	bool Tick(float DeltaSeconds);
	void StartMatch();
	static uint32 DataMark();   // a number of the game's data: two that differ cannot play together

	TUniquePtr<FSDRoomLine> Line;
	TUniquePtr<sd::net::Session> Talk;
	FTSTicker::FDelegateHandle Ticker;
	FString RoomCode;
	bool bHost = false;
	bool bInMatch = false;
	bool bInRound = false;
	bool bBot = false;
	bool bAuto = false;       // (-sdonline)
	bool bWantsPause = false;
	int32 AtGate = 0;         // the last one reached ...
	int32 OpenGate = 0;       // ... and passed
	int32 Round = 0;
	double WaitedSince = 0.0;
	double OpenedAt = 0.0;
	double SlowSince = 0.0;
	double NextWord = 0.0;
};
