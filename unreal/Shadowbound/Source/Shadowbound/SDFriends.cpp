#include "SDFriends.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "SDDatabase.h"
#include "SDFiles.h"
#include "SDOnline.h"
#include "SDProfile.h"
#include "SDSettings.h"
#include "util/Json.h"

namespace
{
	const TCHAR* const kFile = TEXT("Friends");
	// seconds between two words of each kind
	constexpr double kSay = 60.0, kAsk = 60.0, kAskWatched = 8.0, kTell = 20.0;

	void Try(TFunctionRef<void()> What)
	{
		try
		{
			What();
		}
		catch (const std::exception& E)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] friends: %s"), UTF8_TO_TCHAR(E.what()));
		}
	}
}

USDFriends* USDFriends::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<USDFriends>() : nullptr;
}

void USDFriends::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const USDDatabase* Base = Collection.InitializeDependency<USDDatabase>();
	Collection.InitializeDependency<USDProfile>();
	std::vector<std::string> Codes;
	FSDFiles::Load(kFile, [&](const std::string& Text)
	{
		const sd::JsonValue Kept = sd::JsonValue::parse(Text);
		for (const sd::JsonValue& C : Kept.at("added").asArray()) Codes.push_back(C.asString());
		for (const sd::JsonValue& C : Kept.at("untold").asArray()) Untold.push_back(sd::story::code::tidy(C.asString()));
	});
	List.keep(Codes, Base->Code());
	if (Base->IsThere())
	{
		Now = EState::Asking;
		Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USDFriends::Tick), 1.f);
	}
}

void USDFriends::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(Ticker);
	Super::Deinitialize();
}

void USDFriends::Save() const
{
	const auto Listed = [](const std::vector<std::string>& Codes)
	{
		std::string Out;
		for (const std::string& C : Codes) Out += (Out.empty() ? "\"" : ", \"") + C + "\"";
		return "[" + Out + "]";
	};
	FSDFiles::Keep(kFile, "{\"added\": " + Listed(List.added()) + ",\n \"untold\": " + Listed(Untold) + "}\n");
}

double USDFriends::Clock() const
{
	const USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>();
	return Base ? Base->Now() : 0.0;
}

std::vector<sd::story::Friend> USDFriends::Shown() const
{
	return List.list(Clock());
}

bool USDFriends::Add(const FString& Typed)
{
	const std::string Code = sd::story::code::tidy(TCHAR_TO_UTF8(*Typed));
	if (!List.add(Code))
	{
		return false;
	}
	Untold.push_back(Code);
	Save();
	Told = Asked = -1000.0;
	return true;
}

void USDFriends::Remove(const std::string& Code)
{
	List.remove(Code);
	Untold.erase(std::remove(Untold.begin(), Untold.end(), Code), Untold.end());
	Save();
	if (USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>())
	{
		// (neither has added the other any more)
		const std::string& Me = Base->Code();
		Base->Write(Me, "\"links/" + Code + "/" + Me + "\": null, \"links/" + Me + "/" + Code + "\": null");
	}
}

void USDFriends::Watch(bool bOn)
{
	if (bOn && !bWatched) Asked = -1000.0;
	bWatched = bOn;
}

bool USDFriends::Tick(float DeltaSeconds)
{
	const double Time = FPlatformTime::Seconds();
	const USDOnline* Online = GetGameInstance()->GetSubsystem<USDOnline>();
	Room = Online && Online->IsHost() && Online->State() == USDOnline::EState::Looking ? Online->Code() : FString();
	// (once in any case: who adds this player wants to see who it is)
	const bool bAnyone = !List.codes().empty();
	if (Said < 0.0 || Room != SaidRoom || (bAnyone && Time - Said > kSay))
	{
		Said = Time, SaidRoom = Room;
		SayHere();
	}
	if (!Untold.empty() && Time - Told > kTell)
	{
		Told = Time;
		TellThem();
	}
	if (Time - Asked > (bWatched ? kAskWatched : kAsk))
	{
		Asked = Time;
		AskWho();
	}
	return true;
}

void USDFriends::SayHere()
{
	USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>();
	const USDProfile* Profile = GetGameInstance()->GetSubsystem<USDProfile>();
	if (!Base || !Profile)
	{
		return;
	}
	std::string Line = sd::story::Board::lineOf(Profile->Record(), Base->Code(), TCHAR_TO_UTF8(*FSDSettings::Get().Called(FSDSettings::kMe))).toJson();
	Line.pop_back();
	Base->Write(Base->Code(), "\"people/" + Base->Code() + "\": " + Line + ", \"t\": {\".sv\": \"timestamp\"}, \"room\": \"" + TCHAR_TO_UTF8(*Room) + "\"}");
}

void USDFriends::TellThem()
{
	USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>();
	const std::string Name = sd::story::Board::plainName(TCHAR_TO_UTF8(*FSDSettings::Get().Called(FSDSettings::kMe)));
	std::string Parts;
	for (const std::string& Code : Untold) Parts += (Parts.empty() ? "\"links/" : ", \"links/") + Code + "/" + Base->Code() + "\": \"" + Name + "\"";
	const std::vector<std::string> These = Untold;
	const TWeakObjectPtr<USDFriends> Self(this);
	Base->Write(Base->Code(), Parts, [Self, These](bool bTaken)
	{
		if (USDFriends* Friends = Self.Get(); Friends && bTaken)
		{
			std::erase_if(Friends->Untold, [&](const std::string& C) { return std::find(These.begin(), These.end(), C) != These.end(); });
			Friends->Save();
		}
	});
}

void USDFriends::AskWho()
{
	USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>();
	const TWeakObjectPtr<USDFriends> Self(this);
	Base->Read(FString::Printf(TEXT("links/%s.json"), UTF8_TO_TCHAR(Base->Code().c_str())), [Self](const std::string* Text)
	{
		if (USDFriends* Friends = Self.Get())
		{
			Friends->Now = Text ? EState::Ready : EState::Failed;
			if (Text)
			{
				Try([&] { Friends->List.hearLinks(*Text); });
				if (Friends->bWatched) Friends->AskHow();
			}
		}
	});
}

void USDFriends::AskHow()
{
	USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>();
	const TWeakObjectPtr<USDFriends> Self(this);
	for (const std::string& Code : List.codes())
	{
		Base->Read(FString::Printf(TEXT("people/%s.json"), UTF8_TO_TCHAR(Code.c_str())), [Self, Code](const std::string* Text)
		{
			if (USDFriends* Friends = Self.Get(); Friends && Text)
			{
				Try([&]
				{
					Friends->List.hearLine(Code, *Text);
					Friends->List.hearHere(Code, *Text);
				});
			}
		});
	}
}
