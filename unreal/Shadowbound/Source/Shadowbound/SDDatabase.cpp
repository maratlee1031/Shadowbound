#include "SDDatabase.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFiles.h"
#include "util/Json.h"

namespace
{
	const TCHAR* const kFile = TEXT("Board");
	constexpr float kPatience = 10.f;

	std::string Made() { return TCHAR_TO_UTF8(*FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower()); }
	double Here() { return (FDateTime::UtcNow() - FDateTime::FromUnixTimestamp(0)).GetTotalSeconds(); }
}

USDDatabase* USDDatabase::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<USDDatabase>() : nullptr;
}

void USDDatabase::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FSDFiles::Load(kFile, [this](const std::string& Text)
	{
		const sd::JsonValue Kept = sd::JsonValue::parse(Text);
		Line = Kept.string("id", ""), Key = Kept.string("key", ""), Friend = sd::story::code::tidy(Kept.string("code", ""));
	});
	if (Line.empty() || Key.empty() || Friend.empty())
	{
		const FGuid Any = FGuid::NewGuid();
		if (Line.empty()) Line = Made();
		Key = Made();
		Friend = sd::story::code::made(uint64(Any.A) << 32 | Any.B);
		FSDFiles::Keep(kFile, "{\"id\": \"" + Line + "\", \"key\": \"" + Key + "\", \"code\": \"" + Friend + "\"}\n");
	}
	try
	{
		Address = UTF8_TO_TCHAR(sd::JsonValue::parse(FSDFiles::Text(TEXT("online.json"))).string("database", "").c_str());
	}
	catch (const std::exception& E)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SD] online.json: %s"), UTF8_TO_TCHAR(E.what()));
	}
	Address.RemoveFromEnd(TEXT("/"));
	if (!Address.StartsWith(TEXT("https://")))
	{
		Address.Reset();
	}
	FParse::Value(FCommandLine::Get(), TEXT("-sdboard="), Address);   // testing: one on this computer
}

double USDDatabase::Now() const
{
	return Here() + Ahead;
}

void USDDatabase::Write(const std::string& As, const std::string& Parts, TFunction<void(bool)> Done)
{
	if (!IsThere() || !FSDFiles::MayKeep())   // (a filmed run is nobody's)
	{
		return;
	}
	const std::string Whole = "{\"own/" + As + "\": {\"key\": \"" + Key + "\", \"t\": {\".sv\": \"timestamp\"}}, " + Parts + "}";
	const auto Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Address + TEXT("/.json?print=silent"));
	Request->SetVerb(TEXT("PATCH"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(UTF8_TO_TCHAR(Whole.c_str()));
	Request->SetTimeout(kPatience);
	Request->OnProcessRequestComplete().BindWeakLambda(this, [Done](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		const bool bTaken = bOk && Response.IsValid() && EHttpResponseCodes::IsOk(Response->GetResponseCode());
		if (!bTaken) UE_LOG(LogTemp, Warning, TEXT("[SD] the database took nothing (%d)"), Response.IsValid() ? Response->GetResponseCode() : 0);
		if (Done) Done(bTaken);
	});
	Request->ProcessRequest();
}

void USDDatabase::Read(const FString& Path, TFunction<void(const std::string*)> Done)
{
	if (!IsThere())
	{
		Done(nullptr);
		return;
	}
	const auto Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Address + TEXT("/") + Path);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(kPatience);
	Request->OnProcessRequestComplete().BindWeakLambda(this, [this, Done](FHttpRequestPtr, FHttpResponsePtr Response, bool bOk)
	{
		if (!bOk || !Response.IsValid() || Response->GetResponseCode() != EHttpResponseCodes::Ok)
		{
			Done(nullptr);
			return;
		}
		FDateTime Theirs;
		if (FDateTime::ParseHttpDate(Response->GetHeader(TEXT("Date")), Theirs))
		{
			Ahead = double(Theirs.ToUnixTimestamp()) - Here();
		}
		const std::string Text = TCHAR_TO_UTF8(*Response->GetContentAsString());
		Done(&Text);
	});
	Request->ProcessRequest();
}
