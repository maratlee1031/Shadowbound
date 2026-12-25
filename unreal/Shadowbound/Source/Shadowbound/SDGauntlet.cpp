#include "SDGauntlet.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDGameInstance.h"

using sd::fight::Power;
using sd::story::GauntletFight;
using sd::story::GauntletRun;

USDGauntlet* USDGauntlet::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USDGauntlet>() : nullptr;
}

bool USDGauntlet::IsOn() const
{
	const USDGameInstance* GI = Cast<USDGameInstance>(GetGameInstance());
	return Now && GI && GI->HasMatchSetup() && GI->GetMatchSetup().bGauntlet;
}

void USDGauntlet::Start(const FString& Hero)
{
	HeroId = Hero;
	uint32 Seed = uint32(FDateTime::UtcNow().GetTicks() / 10000);
	FParse::Value(FCommandLine::Get(), TEXT("sdseed="), Seed);
	Now = MakeShared<GauntletRun>(TCHAR_TO_UTF8(*HeroId), Seed);
	int32 At = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("sdgauntletat="), At))
	{
		for (; At > 0 && !Now->finished(); --At)
		{
			Now->won(0.8);
			Now->take(0);
		}
	}
	Open();
}

void USDGauntlet::Take(int32 Prize)
{
	if (Now && !Now->prizes().empty())
	{
		Now->take(Prize);
		Open();
	}
}

void USDGauntlet::Open()
{
	USDGameInstance* GI = Cast<USDGameInstance>(GetGameInstance());
	if (!GI)
	{
		return;
	}
	bWon = false;
	const GauntletFight& F = Now->next();
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.Characters[0] = HeroId;
	Setup.Characters[1] = UTF8_TO_TCHAR(F.rival.c_str());
	Setup.Stage = UTF8_TO_TCHAR(F.stage.c_str());
	Setup.bVersusCpu = Setup.bGauntlet = true;
	Setup.bSolo = Setup.bOnline = Setup.bPractice = Setup.bTutorial = false;
	Setup.RoundsToWin = 1;
	Setup.RoundSeconds = 90;
	GI->SetMatchSetup(Setup);
	if (!bHere)
	{
		GI->OpenScreen(ESDScreen::Fight);
	}
}

void USDGauntlet::ReadCommandLine()
{
	static bool bRead = false;
	FString Who;
	if (bRead || !FParse::Value(FCommandLine::Get(), TEXT("sdgauntlet="), Who))
	{
		return;
	}
	bRead = bHere = true;
	Start(Who);
	bHere = false;
}

void USDGauntlet::BeginRound(sd::fight::Fight& Fight) const
{
	Fight.fighter(0).setTerms(Now->terms());
	Fight.fighter(1).setTerms(Now->next().foe);
	for (int32 i = 0; i < 2; ++i)
	{
		Now->arm(Fight.fighter(i), i);
	}
}

void USDGauntlet::FinishMatch(bool bInWon, const sd::fight::Fight& Fight)
{
	bWon = bInWon;
	if (bWon)
	{
		Now->won(double(Fight.fighter(0).health()) / FMath::Max(1, Fight.fighter(0).maxHealth()));
	}
}

FString USDGauntlet::NameOf(const std::string& Id, int32 Level)
{
	const Power::Info* P = Power::find(Id);
	const TCHAR* const Numbers[] = {TEXT(""), TEXT(""), TEXT(" II"), TEXT(" III")};
	return P ? FString(UTF8_TO_TCHAR(P->name.c_str())).ToUpper() + Numbers[FMath::Clamp(Level, 0, 3)] : FString();
}

FString USDGauntlet::TextOf(const std::string& Id, int32 Level)
{
	const Power::Info* P = Power::find(Id);
	return P ? FString(UTF8_TO_TCHAR(P->levels[FMath::Clamp(Level, 1, int32(P->levels.size())) - 1].c_str())) : FString();
}
