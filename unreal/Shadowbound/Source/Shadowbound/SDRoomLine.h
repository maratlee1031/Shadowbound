#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"
#include "SDCoreIncludes.h"

class FSocket;
class FInternetAddr;

// The line between the two computers of a room: finds the other one and carries packets to it and back.
// - In the same house: the one who joins calls out to everybody on the local network, the host answers.
// - Over the internet: each asks a public server how it is seen from outside (STUN), leaves that at a meeting place whose
//   name comes from the room's code (ntfy.sh, a free service that passes notes on; the note is sealed with the code), and
//   both then send to each other at the same moment, which opens the way through their routers. No server stands between
//   them in the fight. Some networks never let that happen (many phones' and companies'): then it says so.
class FSDRoomLine
{
public:
	FSDRoomLine(const FString& Code, bool bHost);
	~FSDRoomLine();

	bool IsOpen() const { return Main != nullptr; }
	const sd::net::RoomKey& Key() const { return *Seal; }

	// sends to the other one: to every address it may have, until it has answered from one
	void Send(const sd::net::Bytes& Packet);
	// call every frame. `Take` gets each packet that came and says whether it is the other one's
	void Update(TFunctionRef<bool(const sd::net::Bytes&)> Take);

	bool HasFound() const { return Other.IsValid(); }     // it has answered
	bool KnowsWhere() const { return Maybe.Num() > 0; }   // ... or left its note
	double KnownFor() const { return KnowsWhere() ? FPlatformTime::Seconds() - KnownAt : 0.0; }
	bool MeetingPlaceDown() const { return NotesFailed >= 4; }
	FString Describe() const;   // for the log: how it got there

	// testing: -sdnetlag=ms -sdnetloss=percent make the line worse than it is; -sdnetonly=lan|net uses only that way
private:
	using FAddress = TSharedPtr<FInternetAddr>;
	// what comes back from the servers, on whatever thread, after this may be gone
	struct FAnswers
	{
		FCriticalSection Lock;
		TArray<FAddress> Servers;    // the STUN servers' addresses
		TArray<FString> Notes;       // what lay at the meeting place
		int32 Failed = 0;
		int32 Done = 0;
	};

	FSocket* OpenSocket(int32 Port);
	void SendTo(FSocket* From, const TArray<uint8>& Raw, const FInternetAddr& To);
	void AskWhoWeAre();
	void ReadStun(const uint8* Data, int32 Size);
	void CallOut();
	void LeaveNote();
	void LookForNote();
	void ReadNote(const FString& Hex);
	void Remember(const FAddress& Address);
	void Receive(FSocket* From, TFunctionRef<bool(const sd::net::Bytes&)> Take);

	TUniquePtr<sd::net::RoomKey> Seal;
	bool bHost = false;
	bool bLan = true;
	bool bNet = true;
	FSocket* Main = nullptr;     // everything goes through it
	FSocket* Ear = nullptr;      // the host's: hears who calls out in the house
	FAddress Other;              // where the other one is
	double OtherAt = 0.0;        // ... last heard from there
	TArray<FAddress> Maybe;      // where it may be
	double KnownAt = 0.0;
	FString Outside;             // "1.2.3.4:5678": how this computer is seen from outside
	uint8 StunId[12];
	TSharedRef<FAnswers, ESPMode::ThreadSafe> Answers;
	double Started = 0.0, NextStun = 0.0, NextCall = 0.0, NextNote = 0.0, NextLook = 0.0;
	int32 Looks = 0;
	int32 NotesFailed = 0;
	FString Left;                // the note as it was left last
	uint64 Nonce = 0;
	double Lag = 0.0, Loss = 0.0;
	TArray<TPair<double, TPair<TArray<uint8>, FAddress>>> Late;   // (testing: packets held back)
};
