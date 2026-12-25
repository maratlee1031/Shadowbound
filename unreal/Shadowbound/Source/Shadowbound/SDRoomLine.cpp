#include "SDRoomLine.h"

#include "Dom/JsonObject.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "IPAddress.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/JsonSerializer.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace
{
	constexpr int32 kHousePort = 47615;        // where a host listens for someone in the same house
	constexpr double kCallEvery = 0.5;         // s
	constexpr double kStunEvery = 1.0;
	constexpr double kStunAgain = 20.0;        // (kept fresh: a router forgets a way that is not used)
	constexpr double kNoteAgain = 240.0;
	constexpr double kLookSoon = 2.5, kLookLater = 6.0;   // (the place allows one visit each five seconds, sixty at once)
	constexpr int32 kSoonLooks = 14;
	constexpr double kSilentFor = 1.5;         // the address in use silent this long: another one that works takes over
	const TCHAR* kStunServers[] = {TEXT("stun.l.google.com"), TEXT("stun.cloudflare.com")};
	constexpr int32 kStunPorts[] = {19302, 3478};
	const TCHAR* kMeetingPlace = TEXT("https://ntfy.sh/");
	constexpr uint32 kStunCookie = 0x2112A442;

	ISocketSubsystem* Sockets() { return ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); }

	sd::net::Bytes ToBytes(const TArray<uint8>& A) { return sd::net::Bytes(A.GetData(), A.GetData() + A.Num()); }
	TArray<uint8> ToArray(const sd::net::Bytes& B) { return TArray<uint8>(B.data(), int32(B.size())); }
}

FSDRoomLine::FSDRoomLine(const FString& Code, bool bInHost)
	: Seal(MakeUnique<sd::net::RoomKey>(TCHAR_TO_UTF8(*Code))), bHost(bInHost), Answers(MakeShared<FAnswers, ESPMode::ThreadSafe>())
{
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("sdnetonly="), Only);
	bLan = Only != TEXT("net");
	bNet = Only != TEXT("lan");
	FParse::Value(FCommandLine::Get(), TEXT("sdnetlag="), Lag);
	FParse::Value(FCommandLine::Get(), TEXT("sdnetloss="), Loss);
	for (uint8& B : StunId)
	{
		B = uint8(FMath::Rand());
	}
	const FGuid Any = FGuid::NewGuid();
	Nonce = uint64(Any.A) << 32 | Any.B;
	Main = OpenSocket(0);
	if (bHost && bLan)
	{
		Ear = OpenSocket(kHousePort);
	}
	Started = FPlatformTime::Seconds();
	if (!bNet)
	{
		return;
	}
	for (int32 i = 0; i < UE_ARRAY_COUNT(kStunServers); ++i)
	{
		Sockets()->GetAddressInfoAsync([Answers = Answers](FAddressInfoResult Result)
		{
			FScopeLock Hold(&Answers->Lock);
			for (const FAddressInfoResultData& R : Result.Results)
			{
				if (R.Address->GetProtocolType() == FName(FNetworkProtocolTypes::IPv4))
				{
					Answers->Servers.Add(R.Address);
					break;
				}
			}
		}, kStunServers[i], *FString::FromInt(kStunPorts[i]), EAddressInfoFlags::Default, FName(FNetworkProtocolTypes::IPv4), ESocketType::SOCKTYPE_Datagram);
	}
}

FSDRoomLine::~FSDRoomLine()
{
	for (FSocket* S : {Main, Ear})
	{
		if (S)
		{
			S->Close();
			Sockets()->DestroySocket(S);
		}
	}
}

FSocket* FSDRoomLine::OpenSocket(int32 Port)
{
	FSocket* S = Sockets()->CreateSocket(FName(NAME_DGram), TEXT("room"), FNetworkProtocolTypes::IPv4);
	if (!S)
	{
		return nullptr;
	}
	TSharedRef<FInternetAddr> Any = Sockets()->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	Any->SetAnyAddress();
	Any->SetPort(Port);
	S->SetReuseAddr(Port != 0);
	S->SetNonBlocking(true);
	S->SetBroadcast(true);
	int32 Got = 0;
	S->SetReceiveBufferSize(256 * 1024, Got);
	if (!S->Bind(*Any))
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] online: port %d could not be opened"), Port);
		Sockets()->DestroySocket(S);
		return nullptr;
	}
	return S;
}

void FSDRoomLine::SendTo(FSocket* From, const TArray<uint8>& Raw, const FInternetAddr& To)
{
	int32 Sent = 0;
	if (From)
	{
		From->SendTo(Raw.GetData(), Raw.Num(), Sent, To);
	}
}

void FSDRoomLine::Send(const sd::net::Bytes& Packet)
{
	if (Loss > 0.0 && FMath::FRand() * 100.0 < Loss)
	{
		return;
	}
	const TArray<uint8> Raw = ToArray(Packet);
	const auto Go = [&](const FAddress& To)
	{
		if (Lag > 0.0)
		{
			Late.Emplace(FPlatformTime::Seconds() + Lag * (0.8 + 0.4 * FMath::FRand()) / 1000.0, MakeTuple(Raw, To));
		}
		else
		{
			SendTo(Main, Raw, *To);
		}
	};
	if (Other.IsValid())
	{
		Go(Other);
		// (the way in use may have stopped working: the others are kept warm)
		if (FPlatformTime::Seconds() - OtherAt < kSilentFor)
		{
			return;
		}
	}
	for (const FAddress& A : Maybe)
	{
		if (!Other.IsValid() || !(*A == *Other))
		{
			Go(A);
		}
	}
}

void FSDRoomLine::Remember(const FAddress& Address)
{
	for (const FAddress& A : Maybe)
	{
		if (*A == *Address)
		{
			return;
		}
	}
	if (Maybe.Num() < 12)
	{
		KnownAt = Maybe.Num() ? KnownAt : FPlatformTime::Seconds();
		Maybe.Add(Address);
	}
}

// "How do you see me?" (a STUN binding request)
void FSDRoomLine::AskWhoWeAre()
{
	TArray<uint8> Ask = {0x00, 0x01, 0x00, 0x00, 0x21, 0x12, 0xA4, 0x42};
	Ask.Append(StunId, UE_ARRAY_COUNT(StunId));
	FScopeLock Hold(&Answers->Lock);
	for (const FAddress& Server : Answers->Servers)
	{
		SendTo(Main, Ask, *Server);
	}
}

void FSDRoomLine::ReadStun(const uint8* Data, int32 Size)
{
	if (Size < 20 || Data[0] != 0x01 || Data[1] != 0x01 || FMemory::Memcmp(Data + 8, StunId, UE_ARRAY_COUNT(StunId)) != 0)
	{
		return;
	}
	for (int32 At = 20; At + 4 <= Size;)
	{
		const int32 Kind = Data[At] << 8 | Data[At + 1], Long = Data[At + 2] << 8 | Data[At + 3];
		if (Kind == 0x0020 && Long >= 8 && At + 12 <= Size && Data[At + 5] == 0x01)   // XOR-MAPPED-ADDRESS, IPv4
		{
			const uint8* V = Data + At + 6;
			const int32 Port = (V[0] << 8 | V[1]) ^ int32(kStunCookie >> 16);
			const uint32 Ip = (uint32(V[2]) << 24 | uint32(V[3]) << 16 | uint32(V[4]) << 8 | V[5]) ^ kStunCookie;
			const FString Now = FString::Printf(TEXT("%u.%u.%u.%u:%d"), Ip >> 24, Ip >> 16 & 255, Ip >> 8 & 255, Ip & 255, Port);
			if (Outside.IsEmpty())
			{
				Outside = Now;
			}
			return;
		}
		At += 4 + (Long + 3) / 4 * 4;
	}
}

// "Is anybody here with this code?" to everybody in the house
void FSDRoomLine::CallOut()
{
	const TArray<uint8> Call = ToArray(Seal->seal({'S', 'D', '?'}, ++Nonce));
	TSharedRef<FInternetAddr> All = Sockets()->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	All->SetBroadcastAddress();
	All->SetPort(kHousePort);
	SendTo(Main, Call, *All);
	// (and this computer itself: two games on one)
	bool bValid = false;
	All->SetIp(TEXT("127.0.0.1"), bValid);
	SendTo(Main, Call, *All);
}

// Where this computer may be reached, for the other one: its addresses in the house (a VPN's too), and from outside
void FSDRoomLine::LeaveNote()
{
	TArray<FAddress> Own;
	Sockets()->GetLocalAdapterAddresses(Own);
	FString Note = Outside;
	for (const FAddress& A : Own)
	{
		const FString Ip = A.IsValid() && A->GetProtocolType() == FName(FNetworkProtocolTypes::IPv4) ? A->ToString(false) : FString();
		if (!Ip.IsEmpty() && !Ip.StartsWith(TEXT("127.")) && !Ip.StartsWith(TEXT("169.254.")))
		{
			Note += FString::Printf(TEXT(" %s:%d"), *Ip, Main->GetPortNo());
		}
	}
	Left = Note;
	const FTCHARToUTF8 Plain(*Note);
	const std::string Hex = sd::net::toHex(Seal->seal(sd::net::Bytes(Plain.Get(), Plain.Get() + Plain.Length()), ++Nonce));
	const auto Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(kMeetingPlace + FString(UTF8_TO_TCHAR(Seal->meetingPlace().c_str())) + (bHost ? TEXT("-h") : TEXT("-g")));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("User-Agent"), TEXT("room/1"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("text/plain"));
	Request->SetContentAsString(UTF8_TO_TCHAR(Hex.c_str()));
	Request->OnProcessRequestComplete().BindLambda([Answers = Answers](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		FScopeLock Hold(&Answers->Lock);
		const bool bGood = bOk && Response.IsValid() && Response->GetResponseCode() == 200;
		Answers->Failed = bGood ? 0 : Answers->Failed + 1;
		UE_LOG(LogTemp, Log, TEXT("[SD] online: note left: %s"), bGood ? TEXT("yes") : TEXT("no"));
	});
	Request->ProcessRequest();
}

void FSDRoomLine::LookForNote()
{
	const auto Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(kMeetingPlace + FString(UTF8_TO_TCHAR(Seal->meetingPlace().c_str())) + (bHost ? TEXT("-g") : TEXT("-h")) + TEXT("/json?poll=1&since=10m"));
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("User-Agent"), TEXT("room/1"));
	Request->OnProcessRequestComplete().BindLambda([Answers = Answers](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		FScopeLock Hold(&Answers->Lock);
		if (!bOk || !Response.IsValid() || Response->GetResponseCode() != 200)
		{
			++Answers->Failed;
			return;
		}
		Answers->Failed = 0;
		// a note a line, the newest last
		TArray<FString> Lines;
		Response->GetContentAsString().ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			TSharedPtr<FJsonObject> O;
			FString Text;
			if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Line), O) && O.IsValid() && O->TryGetStringField(TEXT("message"), Text))
			{
				Answers->Notes.Add(Text);
			}
		}
	});
	Request->ProcessRequest();
}

void FSDRoomLine::ReadNote(const FString& Hex)
{
	const auto Sealed = sd::net::fromHex(TCHAR_TO_UTF8(*Hex));
	const auto Plain = Sealed ? Seal->open(*Sealed) : std::nullopt;
	if (!Plain)
	{
		return;
	}
	TArray<FString> Places;
	FString(int32(Plain->size()), reinterpret_cast<const ANSICHAR*>(Plain->data())).ParseIntoArrayWS(Places);
	for (const FString& Place : Places)
	{
		FString Ip, Port;
		bool bValid = false;
		if (Place.Split(TEXT(":"), &Ip, &Port))
		{
			TSharedRef<FInternetAddr> A = Sockets()->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
			A->SetIp(*Ip, bValid);
			A->SetPort(FCString::Atoi(*Port));
			if (bValid && A->GetPort() > 1023)
			{
				Remember(A);
			}
		}
	}
}

void FSDRoomLine::Receive(FSocket* From, TFunctionRef<bool(const sd::net::Bytes&)> Take)
{
	if (!From)
	{
		return;
	}
	uint8 Raw[2048];
	int32 Size = 0;
	TSharedRef<FInternetAddr> Who = Sockets()->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
	for (int32 i = 0; i < 400 && From->RecvFrom(Raw, sizeof Raw, Size, *Who); ++i)
	{
		if (Size >= 20 && Raw[0] == 0x01 && Raw[1] == 0x01 && Raw[4] == 0x21 && Raw[5] == 0x12)
		{
			ReadStun(Raw, Size);
			continue;
		}
		const sd::net::Bytes Packet(Raw, Raw + Size);
		const auto Plain = Seal->open(Packet);
		if (!Plain)
		{
			continue;
		}
		if (Plain->size() == 3 && (*Plain)[0] == 'S' && (*Plain)[2] == '?')   // someone in the house calls out
		{
			if (bHost)
			{
				Remember(Who->Clone());
			}
			continue;
		}
		if (Take(Packet))
		{
			const double Now = FPlatformTime::Seconds();
			if (!Other.IsValid() || *Other == *Who || Now - OtherAt > kSilentFor)
			{
				if (!Other.IsValid() || !(*Other == *Who))
				{
					Other = Who->Clone();
				}
				OtherAt = Now;
			}
			Remember(Who->Clone());
		}
	}
}

void FSDRoomLine::Update(TFunctionRef<bool(const sd::net::Bytes&)> Take)
{
	const double Now = FPlatformTime::Seconds();
	for (int32 i = Late.Num() - 1; i >= 0; --i)
	{
		if (Late[i].Key <= Now)
		{
			SendTo(Main, Late[i].Value.Key, *Late[i].Value.Value);
			Late.RemoveAtSwap(i);
		}
	}
	Receive(Main, Take);
	Receive(Ear, Take);
	if (bLan && !bHost && !Other.IsValid() && Now >= NextCall)
	{
		NextCall = Now + kCallEvery;
		CallOut();
	}
	if (!bNet || Other.IsValid())
	{
		return;
	}
	if (Now >= NextStun)
	{
		NextStun = Now + (Outside.IsEmpty() ? kStunEvery : kStunAgain);
		AskWhoWeAre();
	}
	// (after a while without an answer, at least the addresses in the house)
	if (Now >= NextNote && (!Outside.IsEmpty() || Now - Started > 4.0))
	{
		NextNote = Now + (Outside.IsEmpty() ? 10.0 : kNoteAgain);
		LeaveNote();
	}
	if (Now >= NextLook)
	{
		NextLook = Now + (++Looks < kSoonLooks ? kLookSoon : kLookLater);
		LookForNote();
	}
	TArray<FString> Notes;
	{
		FScopeLock Hold(&Answers->Lock);
		Notes = MoveTemp(Answers->Notes);
		Answers->Notes.Reset();
		NotesFailed = Answers->Failed;
	}
	// (the newest note counts first: a room of the same code may have been left before)
	for (int32 i = Notes.Num() - 1; i >= 0; --i)
	{
		ReadNote(Notes[i]);
	}
}

FString FSDRoomLine::Describe() const
{
	return FString::Printf(TEXT("%d places known, outside address %s, other one %s"), Maybe.Num(), Outside.IsEmpty() ? TEXT("not known") : TEXT("known"),
		Other.IsValid() ? TEXT("found") : TEXT("not found"));
}
