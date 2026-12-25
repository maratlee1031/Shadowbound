#include "SDStoryMode.h"

#include "Engine/World.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "SDFiles.h"
#include "SDGameInstance.h"

using namespace sd::story;

USDStoryMode* USDStoryMode::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USDStoryMode>() : nullptr;
}

FString USDStoryMode::SavePath()
{
	// (-sdstorysave=name: a test's own file, the player's is left alone)
	FString Name = TEXT("Story");
	FParse::Value(FCommandLine::Get(), TEXT("sdstorysave="), Name);
	return FPaths::ProjectSavedDir() / FPaths::GetCleanFilename(Name) + TEXT(".json");
}

void USDStoryMode::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Story = MakeShared<StoryBook>();
	Done = MakeShared<StoryProgress>();
	try
	{
		*Story = StoryBook::parse(FSDFiles::Text(TEXT("story.json")));
	}
	catch (const std::exception& E)
	{
		UE_LOG(LogTemp, Error, TEXT("[SD] story.json: %s"), UTF8_TO_TCHAR(E.what()));
	}
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *SavePath()))
	{
		try
		{
			*Done = StoryProgress::parse(TCHAR_TO_UTF8(*Text));
		}
		catch (const std::exception& E)
		{
			// a file that can't be read is kept beside the new one, not written over
			UE_LOG(LogTemp, Warning, TEXT("[SD] saved story: %s"), UTF8_TO_TCHAR(E.what()));
			FPlatformFileManager::Get().GetPlatformFile().CopyFile(*(SavePath() + TEXT(".broken")), *SavePath());
		}
	}
}

void USDStoryMode::Save() const
{
	// written beside it first: a game that stops half way through leaves the old one whole
	const FString Path = SavePath(), New = Path + TEXT(".new");
	if (FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(Done->toJson().c_str()), *New, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Move(*Path, *New, true, true);
	}
}

bool USDStoryMode::IsOn() const
{
	const USDGameInstance* GI = Cast<USDGameInstance>(GetGameInstance());
	return GI && GI->HasMatchSetup() && GI->GetMatchSetup().bSolo && (Run.IsValid() || Fight());
}

const StoryFight* USDStoryMode::Fight() const
{
	return Run.IsValid() || FightId.IsEmpty() ? nullptr : Story->fight(TCHAR_TO_UTF8(*FightId));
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
	Setup.bOnline = false;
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
	if (What == TEXT("endless"))
	{
		StartEndless(Who);
	}
	else
	{
		StartFight(What, Who);
	}
	bHere = false;
}

void USDStoryMode::StartFight(const FString& InFight, const FString& InHero)
{
	const StoryFight* F = Story->fight(TCHAR_TO_UTF8(*InFight));
	if (!F)
	{
		return;
	}
	Run.Reset();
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

void USDStoryMode::StartEndless(const FString& InHero)
{
	HeroId = InHero;
	uint32 Seed = uint32(FDateTime::UtcNow().GetTicks() / 10000);
	FParse::Value(FCommandLine::Get(), TEXT("sdseed="), Seed);
	Run = MakeShared<EndlessRun>(TCHAR_TO_UTF8(*HeroId), Seed, Stars());
	OpenEndless();
}

void USDStoryMode::OpenEndless()
{
	const EndlessFight& F = Run->next();
	Open(UTF8_TO_TCHAR(F.rival.c_str()), UTF8_TO_TCHAR(F.stage.c_str()), 1, 90);
}

void USDStoryMode::Again()
{
	if (Run)
	{
		StartEndless(HeroId);
	}
	else
	{
		StartFight(FString(FightId), FString(HeroId));
		bAgain = true;
	}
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

void USDStoryMode::TakeBoon(int32 Offer)
{
	if (Run && Run->choosing())
	{
		Run->take(Offer);
		OpenEndless();
	}
}

sd::fight::FightTerms USDStoryMode::TermsOf(int32 Side) const
{
	if (Run)
	{
		return Side == 0 ? Run->terms() : Run->next().foe;
	}
	const StoryFight* F = Fight();
	return !F ? sd::fight::FightTerms() : Side == 0 ? Done->heroTerms(*F) : F->foe;
}

double USDStoryMode::Skill() const
{
	return Run ? Run->next().skill : Fight() ? Fight()->skill : 0.5;
}

bool USDStoryMode::IsShadow() const
{
	return Run ? Run->next().boss : Fight() && Fight()->shadow;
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
	if (Run)
	{
		if (bWon)
		{
			Run->won(Tally->healthLeft);
		}
		Last.Wins = Run->floor() - 1;
		// (saved after every fight: a run left half way counts as far as it got)
		Last.bNewBest = Done->endlessOver(TCHAR_TO_UTF8(*HeroId), Last.Wins);
		Save();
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
