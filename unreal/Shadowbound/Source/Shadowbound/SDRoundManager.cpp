#include "SDRoundManager.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "SDFateStage.h"
#include "SDFightHUDWidget.h"
#include "SDWordBoard.h"

namespace
{
	constexpr float kRoundWordFor = 1.9f;    // "ROUND n" stays this long (on black), then the opening shot
	constexpr float kFightWordFor = 1.4f;    // "FIGHT" is up this long
	// the match won: seconds from the last blow to the result ...
	constexpr float kResultAfter = 1.8f;
	constexpr float kResultAfterKill = 0.4f;   // ... from the end of an execution
}

void USDRoundManager::Begin(ISDFightHost* InHost, USDFightHUDWidget* InHud, const FSDMatchSetup& Setup)
{
	Host = InHost;
	Hud = InHud;
	Stage = NewObject<USDFateStage>(this);
	Board = NewObject<USDWordBoard>(this);
	if (Hud && Hud->GetWorld())
	{
		Board->Begin(Hud->GetWorld());
	}
	RoundsToWin = FMath::Max(1, Setup.RoundsToWin);
	int32 Seconds = Setup.RoundSeconds;
	FParse::Value(FCommandLine::Get(), TEXT("sdroundtime="), Seconds);   // (testing: short rounds)
	RoundSeconds = float(FMath::Max(10, Seconds));
	Host->SetAutoRestart(false);
	Host->AddFightObserver(this);
	Round = 1;
	Won[0] = Won[1] = 0;
	bOpened = false;
	ShowRounds();
	StartIntro(false);   // the host has already set up the first round
}

void USDRoundManager::End()
{
	if (Stage)
	{
		Stage->End();
	}
	if (Board)
	{
		Board->End();
	}
	if (Host)
	{
		Host->RemoveFightObserver(this);
		Host->SetFightPaused(false);
		Host->HoldInputs(false);
		Host->SetAutoRestart(true);
		Host = nullptr;
	}
	bEnded = true;
}

void USDRoundManager::Say(ESDAnnounceStyle Style, const FString& Big, float Seconds, const FString& Voice, const FString& Small,
	const FString& Note, bool bOverBlack)
{
	if (Hud)
	{
		FSDAnnouncement Call;
		Call.Style = Style;
		Call.Big = Big;
		Call.Small = Small;
		Call.Note = Note;
		Call.Seconds = Seconds;
		Call.Voice = Voice;
		if (bOverBlack)
		{
			Hud->Announce(Call);
		}
		else
		{
			Announce(Call);
		}
	}
}

void USDRoundManager::Announce(const FSDAnnouncement& Call)
{
	if (Board && Board->IsOn())
	{
		Board->Say(Call);
	}
	else if (Hud)
	{
		Hud->Announce(Call);
	}
}

void USDRoundManager::SayWinner(int32 Winner, const FSDFightStatus& Status, float Seconds)
{
	if (Winner < 0 || Winner > 1)
	{
		return;
	}
	// untouched all round: a flawless victory
	const bool bFlawless = Status.Fighters[Winner].Health >= Status.Fighters[Winner].MaxHealth;
	if (bKilled && Hud)
	{
		FSDAnnouncement Call;
		Call.Style = ESDAnnounceStyle::Plate;
		Call.Big = Status.Fighters[Winner].Name.ToUpper();
		Call.Small = TEXT("WINS");
		Call.Seconds = Seconds;
		Call.Voice = TEXT("Wins");
		Hud->Announce(Call);
		return;
	}
	Say(ESDAnnounceStyle::Winner, Status.Fighters[Winner].Name.ToUpper(), Seconds, TEXT("Wins"), TEXT("WINS"),
		bFlawless ? TEXT("FLAWLESS VICTORY") : FString());
}

void USDRoundManager::ShowRounds()
{
	if (Hud)
	{
		Hud->SetRounds(Won[0], Won[1], RoundsToWin);
	}
}

void USDRoundManager::Darken(bool bFightersToo, bool bLamps)
{
	if (Stage && (!Stage->IsOn() || Stage->HidesFighters() != bFightersToo || Stage->HasLamps() != bLamps) && Hud && Hud->GetWorld())
	{
		Stage->Begin(Hud->GetWorld(), bFightersToo, bLamps);
	}
}

void USDRoundManager::Lighten()
{
	if (Stage)
	{
		Stage->End();
	}
}

void USDRoundManager::StartIntro(bool bNewRound)
{
	if (bNewRound)
	{
		bStarting = true;
		Host->StartRound();
		bStarting = false;
	}
	Host->SetFightPaused(true);
	Phase = EPhase::Intro;
	PhaseTime = 0.f;
	TimeLeft = RoundSeconds;
	bSaidFight = false;
	bShot = false;
	NamedFace = -1;
	bFinishing = false;
	ExecutionBy = -1;
	bKilled = false;
	if (Hud)
	{
		Hud->SetClock(FMath::CeilToInt(TimeLeft), FMath::RoundToInt(RoundSeconds));
	}
	Host->PlayIntroShot(false);
	// the match's first round: the two fighters shown first (on the dark stage), its ROUND after them
	bOpening = !bOpened;
	bOpened = true;
	if (bOpening)
	{
		Darken(false, false);
		Host->PlayIntroShot(true);
		return;
	}
	SayRound();
}

void USDRoundManager::SayRound()
{
	// ROUND is said on black alone; the stage is drawn behind the black meanwhile, so it is ready (all
	// loaded, its light settled) when the fight's view comes up
	Lighten();
	Host->HoldBlack(true);
	PhaseTime = 0.f;
	// both one round from the match: FINAL over ROUND; otherwise ROUND over the number
	const bool bFinal = RoundsToWin > 1 && Won[0] == RoundsToWin - 1 && Won[1] == RoundsToWin - 1;
	Say(ESDAnnounceStyle::Round, bFinal ? TEXT("ROUND") : FString::FromInt(Round), kRoundWordFor, FString::Printf(TEXT("Round%d"), Round),
		bFinal ? TEXT("FINAL") : TEXT("ROUND"), FString(), true);
}

void USDRoundManager::OnRoundStarted(const FSDFightStatus& Status)
{
	// the fight was started again from outside (the R key): the same round, from its words
	if (!bStarting && Phase != EPhase::Intro && Phase != EPhase::MatchOver)
	{
		StartIntro(false);
	}
	LastFrame = Status.Frame;
}

void USDRoundManager::EndRound(int32 RoundWinner, ESDFinishKind Kind, float InWait)
{
	if (RoundWinner >= 0)
	{
		++Won[RoundWinner];
	}
	else if (Won[0] + 1 < RoundsToWin && Won[1] + 1 < RoundsToWin)
	{
		// a draw counts as a round for both. One that would decide the match for both is fought again instead
		++Won[0];
		++Won[1];
	}
	if (!bKilled && Won[0] < RoundsToWin && Won[1] < RoundsToWin)
	{
		Darken();   // who won is said on the dark stage (after an execution, and for the match's result, the picture stays as it is)
	}
	LastFinish = Kind;
	ShowRounds();
	Phase = EPhase::RoundOver;
	PhaseTime = 0.f;
	Wait = InWait;
}

void USDRoundManager::Tick(float DeltaSeconds)
{
	if (!Host || bEnded)
	{
		return;
	}
	PhaseTime += DeltaSeconds;
	if (Stage)
	{
		Stage->Tick(DeltaSeconds);
	}
	if (Board)
	{
		Board->Tick(DeltaSeconds);
	}
	if (Hud)
	{
		// the bars stay away from the names to the end of FIGHT, and whenever a call stands in the world
		Hud->StepAside(Phase == EPhase::Intro || ExecutionBy >= 0 || bKilled || (Board && Board->IsSaying()));
	}
	const FSDFightStatus S = Host->GetFightStatus();
	switch (Phase)
	{
	case EPhase::Intro:
		// each face's name behind it, for as long as the shot holds on it
		if (bOpening || bShot)
		{
			float FaceLeft = 0.f;
			const int32 Face = Host->GetIntroFace(FaceLeft);
			if (Face != NamedFace)
			{
				NamedFace = Face;
				if (Face >= 0)
				{
					// 2: the two at once (the Versus shot): both names, each behind its fighter
					const FString Name = Face == 2 ? S.Fighters[0].Name.ToUpper() + TEXT("  VS  ") + S.Fighters[1].Name.ToUpper()
						: S.Fighters[Face].Name.ToUpper();
					Say(ESDAnnounceStyle::Name, Name, FaceLeft, FString());
				}
			}
		}
		if (bOpening)
		{
			// the two have been shown: now the ROUND, on black
			if (!Host->IsIntroOnFaces())
			{
				bOpening = false;
				NamedFace = -1;
				SayRound();
			}
			break;
		}
		if (!bShot)
		{
			// ROUND has gone: the fight's view comes up out of the black
			// (the black stays on until the stage is ready)
			const bool bRoundSaid = PhaseTime >= kRoundWordFor;   // (said on the screen, SayRound)
			if (bRoundSaid && Host->IsStageReady())
			{
				bShot = true;
				Host->HoldBlack(false);
				Host->PlayIntroShot(true);
			}
			break;
		}
		// off the faces: the stage comes back as the camera pulls out
		if (!Host->IsIntroOnFaces() && Stage && Stage->IsOn())
		{
			Lighten();
		}
		if (!Host->IsIntroShotOn() && !bSaidFight)
		{
			bSaidFight = true;
			Say(ESDAnnounceStyle::Fight, TEXT("FIGHT"), kFightWordFor, TEXT("Fight"), FString(), FString(), true);
			// (the two stand ready; nobody moves before the word has gone and the bars are there)
			Host->SetFightPaused(false);
			Host->HoldInputs(true);
			bHeld = true;
			Phase = EPhase::Fight;
			PhaseTime = 0.f;
			LastFrame = S.Frame;
		}
		break;

	case EPhase::Fight:
	{
		// the fight goes on on the stage as it is (until EXECUTION)
		const bool bFightSaid = Board && Board->IsOn() ? !Board->IsSaying() : PhaseTime >= kFightWordFor;
		if (bFightSaid && !bFinishing && ExecutionBy < 0 && Stage && Stage->IsOn())
		{
			Lighten();
		}
		if (bHeld && (Hud ? Hud->AreBarsShown() : PhaseTime >= kFightWordFor))
		{
			bHeld = false;
			Host->HoldInputs(false);
		}
		// the clock counts fight frames, so it stands still while the fight is frozen or slowed
		const int32 Frames = FMath::Max(0, S.Frame - LastFrame);
		LastFrame = S.Frame;
		const bool bRunning = S.Winner < 0 && !S.Fighters[0].bDazed && !S.Fighters[1].bDazed && !bFinishing;
		if (bRunning)
		{
			TimeLeft = FMath::Max(0.f, TimeLeft - Frames / 60.f);
			MatchSeconds += Frames / 60.f;
		}
		if (Hud)
		{
			Hud->SetClock(FMath::CeilToInt(TimeLeft), FMath::RoundToInt(RoundSeconds));
		}
		if (ExecutionBy >= 0 && !S.bExecuting)
		{
			// the kill has played, and its last picture stays up: the winner's name on it, or the match's result
			Host->SetFightPaused(true);
			bKilled = true;
			const int32 Killer = ExecutionBy;
			ExecutionBy = -1;
			const bool bMatch = Won[Killer] + 1 >= RoundsToWin;
			if (!bMatch)
			{
				SayWinner(Killer, S, 3.f);
			}
			EndRound(Killer, ESDFinishKind::Fatality, bMatch ? kResultAfterKill : 3.5f);
			break;
		}
		if (TimeLeft <= 0.f && bRunning)
		{
			Host->SetFightPaused(true);
			Say(ESDAnnounceStyle::Plain, TEXT("TIME"), 2.f, TEXT("Time"));
			// whoever has more of its own health left (they do not all start with the same)
			const int32 H0 = S.Fighters[0].Health * S.Fighters[1].MaxHealth, H1 = S.Fighters[1].Health * S.Fighters[0].MaxHealth;
			TimeWinner = H0 == H1 ? -1 : (H0 > H1 ? 0 : 1);
			bSayTimeWinner = TimeWinner < 0 || Won[TimeWinner] + 1 < RoundsToWin;   // (the match's: the result says it)
			EndRound(TimeWinner, ESDFinishKind::TimeOver, bSayTimeWinner ? 4.6f : 2.5f);
		}
		break;
	}

	case EPhase::RoundOver:
		if (bSayTimeWinner && PhaseTime >= 2.1f)
		{
			bSayTimeWinner = false;
			if (TimeWinner >= 0)
			{
				SayWinner(TimeWinner, S, 2.2f);
			}
			else
			{
				Say(ESDAnnounceStyle::Plain, TEXT("DRAW"), 2.2f, FString());
			}
		}
		if (PhaseTime >= Wait)
		{
			const int32 Leader = Won[0] >= RoundsToWin ? 0 : (Won[1] >= RoundsToWin ? 1 : -1);
			if (Leader >= 0)
			{
				MatchWinner = Leader;
				Phase = EPhase::MatchOver;
				PhaseTime = 0.f;
				FinishMatch();
			}
			else
			{
				++Round;
				StartIntro(true);
			}
		}
		break;

	case EPhase::MatchOver:
		break;
	}
}

void USDRoundManager::FinishMatch()
{
	bEnded = true;
	if (Board && Board->IsOn())
	{
		Board->Hush();
	}
	if (Hud)
	{
		Hud->Hush();
		Hud->ShowBars(false);
	}
	FSDMatchResult Result;
	Result.Winner = MatchWinner;
	Result.RoundsWon[0] = Won[0];
	Result.RoundsWon[1] = Won[1];
	Result.Finish = LastFinish;
	Result.MaxCombo[0] = MaxCombo[0];
	Result.MaxCombo[1] = MaxCombo[1];
	Result.Seconds = MatchSeconds;
	Host->EndMatch(Result);
}

void USDRoundManager::OnFightEvent(const FSDFightEvent& E, const FSDFightStatus& Status)
{
	if (E.Attacker < 0 || E.Attacker > 1)
	{
		return;
	}
	MaxCombo[E.Attacker] = FMath::Max(MaxCombo[E.Attacker], E.Combo);
	if (E.Type == ESDFightEventType::Fatality)
	{
		// EXECUTION goes the moment the kill starts (the kill's own cuts take over); who won is said once
		// the kill has played (Tick)
		if (Board && Board->IsOn())
		{
			Board->Hush();
		}
		else if (Hud)
		{
			Hud->Hush();
		}
		ExecutionBy = E.Attacker;
		Lighten();   // (the film's own cut hides it)
		return;
	}
	if (Phase != EPhase::Fight)
	{
		return;
	}
	if (E.Type == ESDFightEventType::FinishHim)
	{
		bFinishing = true;
		Darken();
		// (up till the kill starts, or till the body falls by itself: FinishHimState's 7 s)
		Say(ESDAnnounceStyle::Fate, TEXT("EXECUTION"), 7.5f, TEXT("Execution"));
		return;
	}
	if (E.Type == ESDFightEventType::KO)
	{
		// knocked out (nobody executed it, or the winner has no execution). In the match's last round: no words
		// (EXECUTION gone too); the result comes a moment later
		const bool bMatch = Won[E.Attacker] + 1 >= RoundsToWin;
		if (bMatch)
		{
			if (Board && Board->IsOn())
			{
				Board->Hush();
			}
			else if (Hud)
			{
				Hud->Hush();
			}
		}
		else
		{
			SayWinner(E.Attacker, Status, 3.f);
		}
		EndRound(E.Attacker, ESDFinishKind::KO, bMatch ? kResultAfter : 4.f);
	}
}
