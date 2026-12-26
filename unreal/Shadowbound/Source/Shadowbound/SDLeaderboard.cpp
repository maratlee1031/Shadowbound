#include "SDLeaderboard.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "SDDatabase.h"
#include "SDProfile.h"
#include "SDSettings.h"
#include "util/Json.h"

USDLeaderboard* USDLeaderboard::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<USDLeaderboard>() : nullptr;
}

void USDLeaderboard::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<USDProfile>();
	Collection.InitializeDependency<USDDatabase>();
}

const std::string& USDLeaderboard::Mine() const
{
	return GetGameInstance()->GetSubsystem<USDDatabase>()->Id();
}

void USDLeaderboard::PutMine()
{
	const USDProfile* Profile = GetGameInstance()->GetSubsystem<USDProfile>();
	if (Profile && Profile->Record().all.fights > 0)
	{
		Board.put(sd::story::Board::lineOf(Profile->Record(), Mine(), TCHAR_TO_UTF8(*FSDSettings::Get().Called(FSDSettings::kMe))));
	}
}

void USDLeaderboard::Send()
{
	PutMine();
	if (const int32 Place = Board.placeOf(Mine()))
	{
		GetGameInstance()->GetSubsystem<USDDatabase>()->Write(Mine(), "\"board/" + Mine() + "\": " + Board.lines()[size_t(Place - 1)].toJson());
	}
}

void USDLeaderboard::Ask()
{
	PutMine();
	const double Time = FPlatformTime::Seconds();
	USDDatabase* Base = GetGameInstance()->GetSubsystem<USDDatabase>();
	if (!Base->IsThere() || Now == EState::Asking || Time - Asked < kAgain)
	{
		return;
	}
	Asked = Time;
	Now = EState::Asking;
	const TWeakObjectPtr<USDLeaderboard> Self(this);
	const auto Hearing = [Self](const std::string* Text)
	{
		if (USDLeaderboard* Leaderboard = Self.Get()) Leaderboard->Hear(Text);
	};
	Base->Read(FString::Printf(TEXT("board.json?orderBy=%%22score%%22&limitToLast=%d"), kShown), [Self, Base, Hearing](const std::string* Text)
	{
		// (a database whose rules don't say to keep them in order refuses to; then all of them)
		if (Text) Hearing(Text);
		else if (Self.IsValid()) Base->Read(TEXT("board.json"), Hearing);
	});
}

void USDLeaderboard::Hear(const std::string* Text)
{
	Now = EState::Failed;
	if (Text)
	{
		try
		{
			Board = sd::story::Board::parse(*Text);
			Now = EState::Ready;
		}
		catch (const std::exception& E)
		{
			UE_LOG(LogTemp, Warning, TEXT("[SD] leaderboard: %s"), UTF8_TO_TCHAR(E.what()));
		}
	}
	PutMine();
}
