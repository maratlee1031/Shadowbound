#include "SDGauntlet.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDGameInstance.h"

using sd::fight::Power;
using sd::fight::Trial;
using sd::story::DuelsRun;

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
	Now = MakeShared<DuelsRun>(TCHAR_TO_UTF8(*HeroId));
	Fight(Now->rival());
}

void USDGauntlet::Fight(const std::string& Rival)
{
	if (Now)
	{
		Now->choose(Rival);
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
	WhyLost.Reset();
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.Characters[0] = HeroId;
	Setup.Characters[1] = UTF8_TO_TCHAR(Now->rival().c_str());
	Setup.Stage = UTF8_TO_TCHAR(DuelsRun::stageOf(Now->rival()));
	Setup.bVersusCpu = Setup.bGauntlet = true;
	Setup.bSolo = Setup.bOnline = Setup.bPractice = Setup.bTutorial = false;
	Setup.RoundsToWin = 1;
	Setup.RoundSeconds = 0;
	GI->SetMatchSetup(Setup);
	if (!bHere)
	{
		GI->OpenScreen(ESDScreen::Fight);
	}
}

void USDGauntlet::ReadCommandLine()
{
	static bool bRead = false;
	FString Who, Rival;
	if (bRead || !FParse::Value(FCommandLine::Get(), TEXT("sdgauntlet="), Who, false))
	{
		return;
	}
	bRead = bHere = true;
	Who.Split(TEXT(","), &Who, &Rival);
	Start(Who);
	if (!Rival.IsEmpty())
	{
		Fight(TCHAR_TO_UTF8(*Rival));
	}
	int32 Lost = 0;
	FParse::Value(FCommandLine::Get(), TEXT("sdlost="), Lost);
	for (; Lost > 0; --Lost)
	{
		Now->lost();
	}
	bHere = false;
}

void USDGauntlet::BeginRound(sd::fight::Fight& Fight) const
{
	Now->prepare(Fight);
}

double USDGauntlet::Pace(sd::fight::Fight& Fight, float DeltaSeconds)
{
	constexpr double kSlow = 0.3;
	constexpr float kReadFor = 1.4f;   // s
	Trial* T = Fight.trial(1);
	if (!T || Fight.fighter(0).health() <= 0 || Fight.fighter(1).health() <= 0)
	{
		Slow = 0.f;
		return 1.0;
	}
	const FString Rival = HeroId.IsEmpty() ? FString() : FString(UTF8_TO_TCHAR(Now->rival().c_str()));
	const bool bTeach = !Taught.Contains(Rival) || Now->help() > 0;
	switch (T->takeNews())
	{
	case Trial::News::Right:
		Taught.Add(Rival);
		Slow = 0.f;
		break;
	case Trial::News::Wrong:   // (the first blow that comes to nothing: this is when it has to be told)
		if (bTeach && T->mood() == Trial::Mood::Danger && T->wrongs() <= 2) Slow = kReadFor;
		break;
	case Trial::News::Warns:
		if (bTeach && T->mood() == Trial::Mood::Danger) Slow = kReadFor;
		break;
	default: break;
	}
	Slow = FMath::Max(0.f, Slow - DeltaSeconds);
	return Slow > 0.f ? kSlow : 1.0;
}

void USDGauntlet::FinishMatch(bool bInWon, const sd::fight::Fight& Fight)
{
	bWon = bInWon;
	if (bWon)
	{
		Now->won();
	}
	else
	{
		Now->lost();
		WhyLost = Fight.trial(1) ? FString(UTF8_TO_TCHAR(Fight.trial(1)->whyLost().c_str())) : FString();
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
