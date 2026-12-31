#pragma once

#include "CoreMinimal.h"
#include "HAL/Runnable.h"

#include <atomic>

#include "SDPadDevices.h"

class FSocket;
class FRunnableThread;

// Phones as controllers. While it is open the game is a small web server of its own on the local network: a phone that
// opens its address (from the QR code on the Controllers page) gets data/phone/pad.html, which looks like an Xbox pad and
// sends what is held back over a WebSocket. Nothing leaves the house and nothing is installed on the phone.
// The address ends in a random word: only who has seen the code gets in. The talking runs on a thread of its own, so a
// screen that is loading does not lose a phone.
class FSDPhonePads : public FRunnable
{
public:
	static FSDPhonePads& Get();
	virtual ~FSDPhonePads() override;

	// opens it (once; it stays open till the game ends). False: no network, or no free port
	bool Open();
	bool IsOpen() const { return Thread != nullptr; }
	const FString& Address() const { return Where; }

	// ---- for FSDPadDevices: the phones that are there
	TArray<FString> Ids();
	TUniquePtr<FSDPadDevice> Make(const FString& Id);

	// ---- for a phone's pad
	bool Read(int32 Phone, FSDPadState& Out);
	void Rumble(int32 Phone, float Strength);
	int32 TripMs(int32 Phone);
	// which player it is (0: nobody's yet), written on it
	void Tell(int32 Phone, int32 Player);

protected:
	virtual uint32 Run() override;
	virtual void Stop() override { bStop = true; }

private:
	static constexpr int32 kMost = 4;         // phones at once
	static constexpr int32 kPort = 27795;     // ... or one of the next ten
	struct FPhone
	{
		int32 Number = 0;
		FSocket* Socket = nullptr;
		bool bTalks = false;           // the web page has opened its WebSocket
		TArray<uint8> In;
		double HeardAt = 0.0;
		// what it holds, and what it pressed since the game last asked (a quick tap between two frames counts)
		uint32 Down = 0;
		uint32 Tapped = 0;
		FVector2f Stick = FVector2f::ZeroVector;
		int32 Trip = 0;
		int32 ShakeSent = 0;
		int32 Player = -1;
	};
	bool Hear(FPhone& P);                      // false: it is gone
	bool Answer(FPhone& P);                    // a web request, once it is all there
	bool Unpack(FPhone& P);                    // the WebSocket's frames
	static bool Send(FPhone& P, const uint8* Data, int32 Size);
	static void Say(FPhone& P, uint8 What, uint8 Value);
	static FString LocalAddress();
	FPhone* Find(int32 Phone);

	FSocket* Door = nullptr;
	FRunnableThread* Thread = nullptr;
	std::atomic<bool> bStop{false};
	FCriticalSection Lock;
	TArray<TUniquePtr<FPhone>> Phones;
	TArray<uint8> Page;
	FString Word;
	FString Where;
	int32 Count = 0;
};
