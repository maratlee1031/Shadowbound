#include "SDPhonePads.h"

#include "HAL/PlatformProcess.h"
#include "Misc/ScopeExit.h"
#include "Misc/OutputDeviceRedirector.h"
#include "HAL/PlatformTime.h"
#include "HAL/RunnableThread.h"
#include "IPAddress.h"
#include "Misc/Base64.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/SecureHash.h"
#include "SDFiles.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	constexpr double kGoneAfter = 3.0;      // s without a word (the page says something four times a second)
	constexpr double kAskWithin = 5.0;      // s a visitor has to ask for the page
	constexpr int32 kLongestAsk = 8192;

	class FSDPhonePad : public FSDPadDevice
	{
	public:
		explicit FSDPhonePad(int32 InPhone) : Phone(InPhone) {}
		virtual ESDPadKind Kind() const override { return ESDPadKind::Xbox; }
		virtual FString Name() const override { return TEXT("Phone"); }
		virtual EVia Via() const override { return EVia::Phone; }
		virtual int32 TripMs() const override { return FSDPhonePads::Get().TripMs(Phone); }
		virtual bool IsSame(const FString& Id) const override { return Id == FString::Printf(TEXT("phone%d"), Phone); }
		virtual bool Read(FSDPadState& Out) override { return FSDPhonePads::Get().Read(Phone, Out); }
		virtual void Rumble(float Strength) override { FSDPhonePads::Get().Rumble(Phone, Strength); }
		virtual void Tell(int32 Player) override { FSDPhonePads::Get().Tell(Phone, Player); }

	private:
		int32 Phone;
	};
}

FSDPhonePads& FSDPhonePads::Get()
{
	static FSDPhonePads Instance;
	return Instance;
}

FSDPhonePads::~FSDPhonePads()
{
	if (Thread)
	{
		Thread->Kill(true);
		delete Thread;
	}
}

FString FSDPhonePads::LocalAddress()
{
	// the address the way out of the house starts from: a computer may have more (Bluetooth, virtual machines) that no
	// phone can reach. (Pointing a UDP socket somewhere sends nothing)
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	FString Found;
	if (FSocket* Probe = Net->CreateSocket(NAME_DGram, TEXT("SDPhoneProbe"), FNetworkProtocolTypes::IPv4))
	{
		TSharedRef<FInternetAddr> To = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
		TSharedRef<FInternetAddr> From = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
		bool bValid = false;
		To->SetIp(TEXT("192.0.2.1"), bValid);
		To->SetPort(9);
		if (bValid && Probe->Connect(*To))
		{
			Probe->GetAddress(*From);
			Found = From->ToString(false);
		}
		Probe->Close();
		Net->DestroySocket(Probe);
	}
	if (Found.IsEmpty() || Found == TEXT("0.0.0.0"))
	{
		bool bAll = false;
		Found = Net->GetLocalHostAddr(*GLog, bAll)->ToString(false);
	}
	return Found;
}

bool FSDPhonePads::Open()
{
	if (IsOpen()) return true;
	if (!FFileHelper::LoadFileToArray(Page, *FSDFiles::At(TEXT("phone/pad.html"))))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] phone pads: no page"));
		return false;
	}
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	int32 Port = kPort;
	for (; Port < kPort + 10 && !Door; ++Port)
	{
		FSocket* Try = Net->CreateSocket(NAME_Stream, TEXT("SDPhoneDoor"), FNetworkProtocolTypes::IPv4);
		TSharedRef<FInternetAddr> Any = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
		Any->SetAnyAddress();
		Any->SetPort(Port);
		if (Try && Try->Bind(*Any) && Try->Listen(8) && Try->SetNonBlocking(true))
		{
			Door = Try;
			break;
		}
		if (Try) Net->DestroySocket(Try);
	}
	if (!Door)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] phone pads: no free port"));
		return false;
	}
	static const TCHAR Letters[] = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
	const FGuid Luck = FGuid::NewGuid();
	Word.Reset();
	for (int32 i = 0; i < 8; ++i) Word.AppendChar(Letters[(Luck[i / 2] >> (i % 2 * 8 + 3)) & 31]);
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("sdphone="), Word);   // (testing: open from the start, under this word)
#endif
	Where = FString::Printf(TEXT("http://%s:%d/%s"), *LocalAddress(), Port, *Word);
	bStop = false;
	Thread = FRunnableThread::Create(this, TEXT("SDPhonePads"), 64 * 1024, TPri_AboveNormal);
	UE_LOG(LogTemp, Log, TEXT("[SD] phone pads: open on port %d"), Port);
	return Thread != nullptr;
}

uint32 FSDPhonePads::Run()
{
	// (a plain Sleep may last 16 ms, a whole picture's time, on a press: this timer keeps to its one)
#if PLATFORM_WINDOWS
	const HANDLE Timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, 0x1F0003 /* TIMER_ALL_ACCESS */);
	const auto Rest = [Timer]
	{
		LARGE_INTEGER In;
		In.QuadPart = -10000;   // 1 ms, in 100 ns
		if (!Timer || !SetWaitableTimer(Timer, &In, 0, nullptr, nullptr, 0) || WaitForSingleObject(Timer, 20) != WAIT_OBJECT_0) FPlatformProcess::Sleep(0.001f);
	};
	ON_SCOPE_EXIT { if (Timer) CloseHandle(Timer); };
#else
	const auto Rest = [] { FPlatformProcess::Sleep(0.001f); };
#endif
	ISocketSubsystem* Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	while (!bStop)
	{
		{
			FScopeLock Hold(&Lock);
			bool bWaits = false;
			while (Door->HasPendingConnection(bWaits) && bWaits)
			{
				FSocket* New = Door->Accept(TEXT("SDPhone"));
				if (!New) break;
				if (Phones.Num() >= kMost * 3)   // (visitors that have only asked for the page count too)
				{
					New->Close();
					Net->DestroySocket(New);
					break;
				}
				New->SetNonBlocking(true);
				New->SetNoDelay(true);
				FPhone& P = *Phones.Emplace_GetRef(MakeUnique<FPhone>());
				P.Number = ++Count;
				P.Socket = New;
				P.HeardAt = FPlatformTime::Seconds();
			}
			for (int32 i = Phones.Num() - 1; i >= 0; --i)
			{
				if (Hear(*Phones[i])) continue;
				if (Phones[i]->bTalks) UE_LOG(LogTemp, Log, TEXT("[SD] phone %d gone"), Phones[i]->Number);
				Phones[i]->Socket->Close();
				Net->DestroySocket(Phones[i]->Socket);
				Phones.RemoveAt(i);
			}
		}
		Rest();
	}
	FScopeLock Hold(&Lock);
	for (const TUniquePtr<FPhone>& P : Phones)
	{
		P->Socket->Close();
		Net->DestroySocket(P->Socket);
	}
	Phones.Reset();
	Door->Close();
	Net->DestroySocket(Door);
	Door = nullptr;
	return 0;
}

bool FSDPhonePads::Hear(FPhone& P)
{
	const double Now = FPlatformTime::Seconds();
	uint8 Buffer[2048];
	for (int32 Times = 0; Times < 16; ++Times)
	{
		int32 Read = 0;
		// (false: closed by the other end)
		if (!P.Socket->Recv(Buffer, sizeof(Buffer), Read)) return false;
		if (Read <= 0) break;
		P.In.Append(Buffer, Read);
		if (P.bTalks) P.HeardAt = Now;
		if (P.In.Num() > kLongestAsk) return false;
	}
	if (Now - P.HeardAt > (P.bTalks ? kGoneAfter : kAskWithin)) return false;
	return P.bTalks ? Unpack(P) : Answer(P);
}

bool FSDPhonePads::Answer(FPhone& P)
{
	const FString Ask = FString::ConstructFromPtrSize(reinterpret_cast<const ANSICHAR*>(P.In.GetData()), P.In.Num());
	const int32 End = Ask.Find(TEXT("\r\n\r\n"));
	if (End == INDEX_NONE) return true;   // (more to come)
	P.In.Reset();
	const auto Head = [&Ask](const TCHAR* Name)
	{
		const int32 At = Ask.Find(FString::Printf(TEXT("\r\n%s:"), Name), ESearchCase::IgnoreCase);
		if (At == INDEX_NONE) return FString();
		const int32 From = At + FCString::Strlen(Name) + 3;
		return Ask.Mid(From, Ask.Find(TEXT("\r\n"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From) - From).TrimStartAndEnd();
	};
	const auto Reply = [&P](const FString& Text, const TArray<uint8>* Body)
	{
		FTCHARToUTF8 Raw(*Text);
		TArray<uint8> All(reinterpret_cast<const uint8*>(Raw.Get()), Raw.Length());
		if (Body) All.Append(*Body);
		return Send(P, All.GetData(), All.Num());
	};
	if (!Ask.StartsWith(FString::Printf(TEXT("GET /%s "), *Word), ESearchCase::CaseSensitive))
	{
		Reply(TEXT("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"), nullptr);
		return false;
	}
	const FString Key = Head(TEXT("Sec-WebSocket-Key"));
	if (Key.IsEmpty())
	{
		Reply(FString::Printf(TEXT("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nContent-Length: %d\r\n\r\n"), Page.Num()), &Page);
		P.HeardAt = FPlatformTime::Seconds();
		return true;   // (the browser closes it, or it is let go in a moment)
	}
	int32 Talking = 0;
	for (const TUniquePtr<FPhone>& Other : Phones) Talking += Other->bTalks ? 1 : 0;
	if (Talking >= kMost) return false;
	const FTCHARToUTF8 Both(*(Key + TEXT("258EAFA5-E914-47DA-95CA-C5AB0DC85B11")));
	uint8 Hash[FSHA1::DigestSize];
	FSHA1::HashBuffer(Both.Get(), Both.Length(), Hash);
	if (!Reply(FString::Printf(TEXT("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n"),
		*FBase64::Encode(Hash, sizeof(Hash))), nullptr)) return false;
	P.bTalks = true;
	P.HeardAt = FPlatformTime::Seconds();
	UE_LOG(LogTemp, Log, TEXT("[SD] phone %d is there"), P.Number);
	return true;
}

bool FSDPhonePads::Unpack(FPhone& P)
{
	// only what the page sends: short, masked, whole frames
	int32 At = 0;
	while (P.In.Num() - At >= 6)
	{
		const uint8* Raw = P.In.GetData() + At;
		const int32 What = Raw[0] & 15;
		const int32 Size = Raw[1] & 127;
		if (!(Raw[1] & 128) || Size > 125 || What == 8) return false;
		if (P.In.Num() - At < 6 + Size) break;
		uint8 Body[125];
		for (int32 i = 0; i < Size; ++i) Body[i] = Raw[6 + i] ^ Raw[2 + i % 4];
		At += 6 + Size;
		if (What != 2 || Size != 8) continue;
		const uint32 Held = (uint32(Body[0]) | uint32(Body[1]) << 8 | uint32(Body[2]) << 16) & ((1u << uint32(ESDPadButton::Count)) - 1);
		P.Tapped |= Held & ~P.Down;
		P.Down = Held;
		P.Stick = FVector2f(int8(Body[4]) / 127.f, int8(Body[5]) / 127.f).GetClampedToMaxSize(1.f);
		P.Trip = Body[7];
		Say(P, 1, Body[6]);
	}
	P.In.RemoveAt(0, At, EAllowShrinking::No);
	return true;
}

bool FSDPhonePads::Send(FPhone& P, const uint8* Data, int32 Size)
{
	const double Until = FPlatformTime::Seconds() + 0.25;
	for (int32 Gone = 0; Gone < Size;)
	{
		int32 Sent = 0;
		if (P.Socket->Send(Data + Gone, Size - Gone, Sent) && Sent > 0) Gone += Sent;
		else if (FPlatformTime::Seconds() > Until) return false;
		else FPlatformProcess::Sleep(0.001f);
	}
	return true;
}

void FSDPhonePads::Say(FPhone& P, uint8 What, uint8 Value)
{
	// (one that does not take it now does without: the next is on its way)
	const uint8 Frame[] = {0x82, 2, What, Value};
	int32 Sent = 0;
	P.Socket->Send(Frame, sizeof(Frame), Sent);
}

FSDPhonePads::FPhone* FSDPhonePads::Find(int32 Phone)
{
	for (const TUniquePtr<FPhone>& P : Phones)
		if (P->Number == Phone && P->bTalks) return P.Get();
	return nullptr;
}

TArray<FString> FSDPhonePads::Ids()
{
	TArray<FString> Out;
	if (!IsOpen()) return Out;
	FScopeLock Hold(&Lock);
	for (const TUniquePtr<FPhone>& P : Phones)
		if (P->bTalks) Out.Add(FString::Printf(TEXT("phone%d"), P->Number));
	return Out;
}

TUniquePtr<FSDPadDevice> FSDPhonePads::Make(const FString& Id) { return MakeUnique<FSDPhonePad>(FCString::Atoi(*Id.RightChop(5))); }

bool FSDPhonePads::Read(int32 Phone, FSDPadState& Out)
{
	FScopeLock Hold(&Lock);
	FPhone* P = Find(Phone);
	if (!P) return false;
	Out.Buttons = P->Down | P->Tapped;
	Out.Stick = P->Stick;
	P->Tapped = 0;
	return true;
}

void FSDPhonePads::Rumble(int32 Phone, float Strength)
{
	FScopeLock Hold(&Lock);
	FPhone* P = Find(Phone);
	const int32 Shake = FMath::RoundToInt(FMath::Clamp(Strength, 0.f, 1.f) * 200.f);
	if (P && Shake != P->ShakeSent)
	{
		P->ShakeSent = Shake;
		Say(*P, 2, uint8(Shake));
	}
}

int32 FSDPhonePads::TripMs(int32 Phone)
{
	FScopeLock Hold(&Lock);
	const FPhone* P = Find(Phone);
	return P ? P->Trip : 0;
}

void FSDPhonePads::Tell(int32 Phone, int32 Player)
{
	FScopeLock Hold(&Lock);
	FPhone* P = Find(Phone);
	if (P && P->Player != Player)
	{
		P->Player = Player;
		Say(*P, 3, uint8(Player));
	}
}
