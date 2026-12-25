#include "SDOnline.h"

#include <algorithm>

#include "Engine/Engine.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "SDFiles.h"
#include "SDGameInstance.h"
#include "SDSettings.h"

namespace
{
	constexpr uint32 kVersion = 2;            // goes up when the rules in the code change
	constexpr double kGiveUpAfter = 25.0;     // s of trying the addresses the other one left
	const TCHAR* kData[] = {TEXT("kombat.json"), TEXT("kombat_clips.json")};
}

USDOnline* USDOnline::Get(const UObject* WorldContext)
{
	const USDGameInstance* GI = USDGameInstance::Get(WorldContext);
	return GI ? GI->GetSubsystem<USDOnline>() : nullptr;
}

void USDOnline::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USDOnline::Tick));
	FString Auto;
	TArray<FString> Parts;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdonline="), Auto, false) && Auto.ParseIntoArray(Parts, TEXT(",")) == 3)
	{
		bAuto = true;
		bBot = FParse::Param(FCommandLine::Get(), TEXT("sdnetbot"));
		Open(Parts[1], Parts[0] == TEXT("host"));
		Mine()->hero = TCHAR_TO_UTF8(*Parts[2]);
	}
}

void USDOnline::Deinitialize()
{
	Leave();
	FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
	Super::Deinitialize();
}

uint32 USDOnline::DataMark()
{
	static uint32 Mark = 0;
	if (!Mark)
	{
		Mark = kVersion;
		for (const TCHAR* Name : kData)
		{
			std::string Text = FSDFiles::Text(Name);
			Text.erase(std::remove(Text.begin(), Text.end(), '\r'), Text.end());
			Mark = FCrc::MemCrc32(Text.data(), int32(Text.size()), Mark);
		}
	}
	return Mark;
}

void USDOnline::Open(const FString& InCode, bool bInHost)
{
	Leave();
	RoomCode = InCode;
	bHost = bInHost;
	OpenedAt = FPlatformTime::Seconds();
	Line = MakeUnique<FSDRoomLine>(RoomCode, bHost);
	const FGuid Any = FGuid::NewGuid();
	Talk = MakeUnique<sd::net::Session>(Line->Key(), bHost, DataMark(), uint64(Any.C) << 32 | Any.D,
		[this](const sd::net::Bytes& Packet) { if (Line) Line->Send(Packet); });
	Talk->mine().name = TCHAR_TO_UTF8(*FSDSettings::Get().PlayerName());
	Talk->mine().hero = "oni";
	Talk->mine().stage = "dojo";
	UE_LOG(LogTemp, Log, TEXT("[SD] online: a room %s"), bHost ? TEXT("made") : TEXT("looked for"));
}

void USDOnline::CreateRoom()
{
	const FGuid Any = FGuid::NewGuid();
	Open(UTF8_TO_TCHAR(sd::net::RoomCode::make(uint64(Any.A) << 32 | Any.B).c_str()), true);
}

bool USDOnline::JoinRoom(const FString& Typed)
{
	const std::string Tidy = sd::net::RoomCode::tidy(TCHAR_TO_UTF8(*Typed));
	if (Tidy.empty())
	{
		return false;
	}
	Open(UTF8_TO_TCHAR(Tidy.c_str()), false);
	return true;
}

void USDOnline::Leave()
{
	if (Talk)
	{
		if (Talk->state() == sd::net::Session::State::Together)
		{
			Talk->leave(FPlatformTime::Seconds());
		}
		UE_LOG(LogTemp, Log, TEXT("[SD] online: left the room"));
	}
	Talk.Reset();
	Line.Reset();
	bInMatch = bInRound = false;
	WaitedSince = 0.0;
	RoomCode.Empty();
}

USDOnline::EState USDOnline::State() const
{
	using S = sd::net::Session::State;
	if (!Talk)
	{
		return EState::Off;
	}
	if (!Trouble().IsEmpty())
	{
		return EState::Broken;
	}
	return Talk->state() == S::Meeting ? EState::Looking : bInMatch ? EState::Match : EState::Room;
}

FString USDOnline::Trouble() const
{
	using S = sd::net::Session::State;
	if (!Talk || !Line)
	{
		return FString();
	}
	switch (Talk->state())
	{
	case S::Left: return TEXT("The other player has left.");
	case S::Lost: return TEXT("The connection to the other player was lost.");
	case S::Unlike: return TEXT("The two games are not the same version.");
	case S::Meeting:
		if (!Line->IsOpen())
		{
			return TEXT("This computer could not open a connection.");
		}
		if (Line->KnownFor() > kGiveUpAfter)
		{
			return TEXT("The other computer was found, but one of the two networks does not let players connect to each other. Try the same Wi-Fi, or another network.");
		}
		break;
	default: break;
	}
	return Talk->apart() ? FString(TEXT("The two games no longer showed the same fight, so the match was stopped.")) : FString();
}

FString USDOnline::Words() const
{
	const FString Bad = Trouble();
	if (!Bad.IsEmpty() || !Line)
	{
		return Bad;
	}
	if (Talk->state() == sd::net::Session::State::Together)
	{
		return FString();
	}
	if (Line->KnowsWhere())
	{
		return TEXT("Found. Connecting...");
	}
	if (Line->MeetingPlaceDown())
	{
		return TEXT("No internet: only a player on the same network can be found.");
	}
	return bHost ? TEXT("Waiting for the other player...") : TEXT("Looking for the room...");
}

void USDOnline::SetReady()
{
	if (Talk)
	{
		Talk->mine().ready = true;
	}
}

bool USDOnline::Tick(float DeltaSeconds)
{
	if (!Talk || !Line)
	{
		return true;
	}
	const double Now = FPlatformTime::Seconds();
	Line->Update([this, Now](const sd::net::Bytes& Packet) { return Talk->receive(Packet, Now); });
	Talk->update(Now);
	if (Now >= NextWord)
	{
		NextWord = Now + 5.0;
		UE_LOG(LogTemp, Log, TEXT("[SD] online: state %d, %s, ping %d ms, round %d frame %d delay %d"), int32(Talk->state()), *Line->Describe(), PingMs(),
			Talk->steps().round(), Talk->steps().frame(), Talk->steps().delay());
	}
	if (bAuto && !bInMatch && Talk->state() == sd::net::Session::State::Together && Talk->ping() > 0.0 && !Talk->theirs().hero.empty())
	{
		SetReady();
	}
	if (!bInMatch && Talk->mayStart())
	{
		StartMatch();
	}
	return true;
}

void USDOnline::StartMatch()
{
	USDGameInstance* GI = Cast<USDGameInstance>(GetGameInstance());
	if (!GI || !GI->GetWorld())
	{
		return;
	}
	Talk->startMatch();
	bInMatch = true;
	bInRound = false;
	Round = 0;
	WaitedSince = 0.0;
	const sd::net::LobbyState& Left = bHost ? Talk->mine() : Talk->theirs();
	const sd::net::LobbyState& Right = bHost ? Talk->theirs() : Talk->mine();
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.Characters[0] = UTF8_TO_TCHAR(Left.hero.c_str());
	Setup.Characters[1] = UTF8_TO_TCHAR(Right.hero.c_str());
	Setup.Stage = UTF8_TO_TCHAR(Talk->rules().stage.c_str());
	Setup.RoundsToWin = FMath::Clamp(Talk->rules().rounds, 1, 5);
	Setup.RoundSeconds = FMath::Clamp(Talk->rules().seconds, 0, 300);
	Setup.bVersusCpu = Setup.bPractice = Setup.bTutorial = Setup.bSolo = Setup.bGauntlet = false;
	Setup.bOnline = true;
	GI->SetMatchSetup(Setup);
	UE_LOG(LogTemp, Log, TEXT("[SD] online: match %d, %s against %s on %s"), Talk->match(), *Setup.Characters[0], *Setup.Characters[1], *Setup.Stage);
	GI->OpenScreen(ESDScreen::Fight);
}

void USDOnline::BeginRound()
{
	if (Talk)
	{
		Talk->beginRound(++Round);
		bInRound = true;
		UE_LOG(LogTemp, Log, TEXT("[SD] online: round %d begins, delay %d"), Round, Talk->steps().delay());
	}
}

bool USDOnline::Step(TFunctionRef<sd::fight::FrameInput()> Buttons, sd::fight::FrameInput (&Out)[2])
{
	if (!Talk)
	{
		return false;
	}
	const double Now = FPlatformTime::Seconds();
	// (what came since the last picture)
	Line->Update([this, Now](const sd::net::Bytes& Packet) { return Talk->receive(Packet, Now); });
	if (Talk->steps().wants())
	{
		Talk->press(Buttons(), Now);
	}
	if (!Talk->roundReady())
	{
		WaitedSince = WaitedSince > 0.0 ? WaitedSince : Now;
		return false;
	}
	WaitedSince = 0.0;
	const auto Both = Talk->next();
	Out[0] = Both.first;
	Out[1] = Both.second;
	return true;
}

void USDOnline::Stands(const sd::fight::Fight& Fight)
{
	if (Talk)
	{
		Talk->stands(Talk->steps().frame(), Fight.checksum());
	}
}

void USDOnline::MatchOver()
{
	bInMatch = bInRound = false;
	WaitedSince = 0.0;
}
