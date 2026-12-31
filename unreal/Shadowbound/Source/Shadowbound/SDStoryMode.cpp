#include "SDStoryMode.h"

#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDFiles.h"
#include "SDGameInstance.h"

using namespace sd::story;

USDStoryMode* USDStoryMode::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USDStoryMode>() : nullptr;
}

void USDStoryMode::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Story = MakeShared<StoryBook>();
	Done = MakeShared<StoryProgress>();
	try
	{
		*Story = StoryBook::parse(FSDFiles::Text(TEXT("redmoon.json")));
	}
	catch (const std::exception& E)
	{
		UE_LOG(LogTemp, Error, TEXT("[SD] redmoon.json: %s"), UTF8_TO_TCHAR(E.what()));
	}
	FSDFiles::Load(TEXT("RedMoon"), [this](const std::string& Text) { *Done = StoryProgress::parse(Text); });
}

void USDStoryMode::Save() const
{
	FSDFiles::Keep(TEXT("RedMoon"), Done->toJson());
}

bool USDStoryMode::IsOn() const
{
	const USDGameInstance* GI = Cast<USDGameInstance>(GetGameInstance());
	return GI && GI->HasMatchSetup() && GI->GetMatchSetup().bSolo && Fight();
}

const StoryFight* USDStoryMode::Fight() const
{
	return FightId.IsEmpty() ? nullptr : Story->fight(TCHAR_TO_UTF8(*FightId));
}

void USDStoryMode::Open(const FString& Rival, const FString& Stage, int32 Rounds, int32 Seconds)
{
	USDGameInstance* GI = Cast<USDGameInstance>(GetGameInstance());
	if (!GI)
	{
		return;
	}
	Tally = MakeShared<MatchTally>();
	Last = FSDSoloOutcome();
	FSDMatchSetup Setup = GI->GetMatchSetup();
	Setup.Characters[0] = HeroId;
	Setup.Characters[1] = Rival.IsEmpty() ? HeroId : Rival;
	Setup.Stage = Stage;
	Setup.bVersusCpu = Setup.bSolo = true;
	Setup.bOnline = Setup.bGauntlet = false;
	Setup.bPractice = Setup.bTutorial = false;
	Setup.RoundsToWin = Rounds;
	Setup.RoundSeconds = Seconds;
	GI->SetMatchSetup(Setup);
	if (!bHere)
	{
		GI->OpenScreen(ESDScreen::Fight);
	}
}

void USDStoryMode::ReadCommandLine()
{
	static bool bRead = false;
	FString What, Who;
	if (bRead || !FParse::Value(FCommandLine::Get(), TEXT("sdstory="), What, false))
	{
		return;
	}
	bRead = true;
	bHere = true;
	What.Split(TEXT(","), &What, &Who);
	const Chapter* C = Story->chapterOf(TCHAR_TO_UTF8(*What));
	Who = !Who.IsEmpty() ? Who : C && !C->hero.empty() ? FString(UTF8_TO_TCHAR(C->hero.c_str())) : FString(TEXT("oni"));
	StartFight(What, Who);
	bHere = false;
}

void USDStoryMode::StartFight(const FString& InFight, const FString& InHero)
{
	const StoryFight* F = Story->fight(TCHAR_TO_UTF8(*InFight));
	if (!F)
	{
		return;
	}
	bAgain = bOwed = false;
	FightId = InFight;
	HeroId = F->as.empty() ? InHero : FString(UTF8_TO_TCHAR(F->as.c_str()));
	if (F->lost)
	{
		// from its first moment on it is not to be fought again: whoever leaves in the middle comes back to what follows
		bOwed = Done->owed == F->id;
		Done->owed = F->id;
		Save();
	}
	Open(UTF8_TO_TCHAR(F->rival.c_str()), UTF8_TO_TCHAR(F->stage.c_str()), F->rounds, F->seconds);
}

void USDStoryMode::Again()
{
	StartFight(FString(FightId), FString(HeroId));
	bAgain = true;
}

bool USDStoryMode::HasNext() const
{
	return Fight() && Done->next(*Story, Fight()->id);
}

void USDStoryMode::Next()
{
	if (const StoryFight* F = Fight() ? Done->next(*Story, Fight()->id) : nullptr)
	{
		StartFight(UTF8_TO_TCHAR(F->id.c_str()), UTF8_TO_TCHAR(Story->chapterOf(F->id)->hero.c_str()));
	}
}

bool USDStoryMode::OffersHelp() const
{
	return Fight() && !Fight()->help.empty() && !Done->helped.count(Fight()->id);
}

void USDStoryMode::TakeHelp()
{
	Done->helped.insert(Fight()->id);
	Save();
}

bool USDStoryMode::IsParting() const
{
	return Fight() && Done->isParting(*Story, Fight()->id);
}

void USDStoryMode::TakeWay(int32 Answer)
{
	Done->path = Story->endings()[FMath::Clamp(Answer, 0, int32(Story->endings().size()) - 1)].id;
	Save();
}

sd::fight::FightTerms USDStoryMode::TermsOf(int32 Side) const
{
	const StoryFight* F = Fight();
	return !F ? sd::fight::FightTerms() : Side == 0 ? Done->heroTerms(*F) : F->foe;
}

double USDStoryMode::Skill() const
{
	return Fight() ? Fight()->skill : 0.5;
}

bool USDStoryMode::IsShadow() const
{
	return Fight() && Fight()->shadow;
}

bool USDStoryMode::IsHeroShadow() const
{
	return Fight() && Fight()->heroShadow;
}

FString USDStoryMode::HeroName(const FString& Usual) const
{
	return IsHeroShadow() ? FString(TEXT("Shadow")) : Usual;
}

FString USDStoryMode::RivalName(const FString& Usual) const
{
	return IsKing() ? FString(TEXT("The King")) : IsShadow() ? FString(TEXT("Shadow")) : Usual;
}

FString USDStoryMode::Music() const
{
	const FString Own = Fight() ? FString(UTF8_TO_TCHAR(Fight()->music.c_str())) : FString();
	return !Own.IsEmpty() ? Own : IsKing() ? FString(TEXT("king")) : IsShadow() ? FString(TEXT("shadow")) : FString();
}

bool USDStoryMode::IsKing() const
{
	return Fight() && Fight()->king;
}

// the hand from the morning after the heir's death on, and a part more for each time the King helped
int32 USDStoryMode::Stains() const
{
	if (!Fight() || Fight()->heroShadow || HeroId != TEXT("oni") || !Done->won("tool_2"))
	{
		return 0;
	}
	return Marks();
}

int32 USDStoryMode::Marks() const
{
	return 1 + (Done ? int32(Done->helped.size()) : 0);
}

FString USDStoryMode::FilmsOf(const std::string& Films) const
{
	TArray<FString> Names;
	FString(UTF8_TO_TCHAR(Films.c_str())).ParseIntoArray(Names, TEXT("+"));
	const bool bHelped = Fight() && (Fight()->help.empty() ? !Done->helped.empty() : Done->helped.count(Fight()->id) > 0);
	Names.RemoveAll([bHelped](const FString& Name) { return Name.EndsWith(TEXT("?")) && !bHelped; });
	return FString::Join(Names, TEXT("+")).Replace(TEXT("?"), TEXT(""));
}

void USDStoryMode::BeginRound(sd::fight::Fight& InFight)
{
	for (int32 i = 0; i < 2; ++i)
	{
		InFight.fighter(i).setTerms(TermsOf(i));
	}
	if (Tally)
	{
		Tally->beginRound(InFight);
	}
}

void USDStoryMode::EndRound(int32 Winner)
{
	if (Tally)
	{
		Tally->endRound(Winner);
	}
}

const FSDSoloOutcome& USDStoryMode::FinishMatch(bool bWon)
{
	Last = FSDSoloOutcome();
	Last.bWon = bWon;
	if (!Tally)
	{
		return Last;
	}
	const StoryFight* F = Fight();
	const Chapter* C = F ? Story->chapterOf(F->id) : nullptr;
	if (!C)
	{
		return Last;
	}
	if (F->rival.empty() || F->lost)
	{
		Done->pass(F->id);
		Done->owed.clear();
	}
	Last.Stars = F->lost || F->rival.empty() ? 0 : Tally->stars(*F, bWon);
	Last.NewStars = Done->addStars(F->id, Last.Stars);
	for (const Goal& G : F->goals)
	{
		FString Words = UTF8_TO_TCHAR(G.text().c_str());
		if (const int32 Got = Tally->progress(G); G.amount > 0 && !Tally->met(G, true) && Got > 0)
		{
			Words += FString::Printf(TEXT("  (%d)"), Got);
		}
		Last.Goals.Add(Words);
	}
	const bool bOver = bWon || F->lost;
	const StoryFight* Then = bOver ? Done->next(*Story, F->id) : nullptr;
	Last.bStoryDone = bOver && !Then;
	if (Last.bStoryDone && !F->path.empty())
	{
		Done->endings.insert(F->path);
	}
	// a chapter's end is a place to stop at; anywhere else the story goes straight on
	Last.bGoOn = Then && Story->chapterOf(Then->id) == C;
	Last.bChapterDone = bOver && !Last.bGoOn;
	Save();
	return Last;
}
