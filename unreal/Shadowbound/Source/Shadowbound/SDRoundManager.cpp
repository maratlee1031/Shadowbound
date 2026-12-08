#include "SDRoundManager.h"

#include "Misc/PackageName.h"
#include "SDFateStage.h"
#include "SDFightHUDWidget.h"
#include "SDWordBoard.h"

namespace
{
	constexpr float kRoundWordFor = 1.9f;    // "ROUND n" stays this long (on black), then the opening shot
	constexpr int32 kFatalityFrames = 150;   // the kill's length in fight frames (the host's cinematic)
	constexpr float kFightWordFor = 1.4f;    // "FIGHT" is up this long
	// the match won: seconds from the last blow to the winner's shot (MK1: about 2) ...
	constexpr float kVictoryAfter = 1.8f;
	constexpr float kKillAfter = 0.8f;       // ... from the end of a fatality's kill
	constexpr float kPlateFor = 1.9f;        // "<NAME> WINS" up under the last pose this long, then the result
	constexpr float kVictoryAtMost = 15.f;   // (the shot cut off after this long, whatever happens)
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
	RoundSeconds = float(FMath::Max(10, Setup.RoundSeconds));
	Host->SetAutoRestart(false);
	Host->AddFightObserver(this);
	Round = 1;
	Won[0] = Won[1] = 0;
	bOpened = false;
	bVictory = bPlate = false;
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
	if (Host && !bEnded)
	{
		Host->RemoveFightObserver(this);
		Host->SetFightPaused(false);
		Host->SetAutoRestart(true);
	}
	bEnded = true;
}

void USDRoundManager::Say(ESDAnnounceStyle Style, const FString& Big, float Seconds, const FString& Voice, const FString& Small,
	const FString& Note)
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
		Announce(Call);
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
	bSaidWinner = true;
	// untouched all round: a flawless victory
	const bool bFlawless = Status.Fighters[Winner].Health >= Status.Fighters[Winner].MaxHealth;
	Say(ESDAnnounceStyle::Winner, Status.Fighters[Winner].Id.ToUpper(), Seconds, TEXT("Wins"), TEXT("WINS"),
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
	bSaidWinner = false;
	FatalityFrame = -1;
	if (Hud)
	{
		Hud->SetClock(FMath::CeilToInt(TimeLeft), FMath::RoundToInt(RoundSeconds));
	}
	Host->PlayIntroShot(false);
	// EXECUTION only in a round that wins the match: out of health there, a fighter waits for it
	for (int32 i = 0; i < 2; ++i)
	{
		Host->SetExecutable(i, Won[1 - i] + 1 >= RoundsToWin);
	}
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
	Darken(true);   // ROUND is said on black alone
	PhaseTime = 0.f;
	// both one round from the match: FINAL over ROUND; otherwise ROUND over the number
	const bool bFinal = RoundsToWin > 1 && Won[0] == RoundsToWin - 1 && Won[1] == RoundsToWin - 1;
	Say(ESDAnnounceStyle::Round, bFinal ? TEXT("ROUND") : FString::FromInt(Round), kRoundWordFor, FString::Printf(TEXT("Round%d"), Round),
		bFinal ? TEXT("FINAL") : TEXT("ROUND"));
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
	Darken();   // who won is said on the dark stage
	if (RoundWinner >= 0)
	{
		++Won[RoundWinner];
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
					const FString Name = Face == 2 ? S.Fighters[0].Id.ToUpper() + TEXT("  VS  ") + S.Fighters[1].Id.ToUpper()
						: S.Fighters[Face].Id.ToUpper();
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
			const bool bRoundSaid = Board && Board->IsOn() ? !Board->IsSaying() : PhaseTime >= kRoundWordFor;
			if (bRoundSaid)
			{
				bShot = true;
				Darken(false, false);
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
			Say(ESDAnnounceStyle::Fight, TEXT("FIGHT"), kFightWordFor, TEXT("Fight"));
			Host->SetFightPaused(false);
			Phase = EPhase::Fight;
			PhaseTime = 0.f;
			LastFrame = S.Frame;
		}
		break;

	case EPhase::Fight:
	{
		// the fight goes on on the stage as it is (until EXECUTION)
		const bool bFightSaid = Board && Board->IsOn() ? !Board->IsSaying() : PhaseTime >= kFightWordFor;
		if (bFightSaid && !bFinishing && FatalityFrame < 0 && Stage && Stage->IsOn())
		{
			Lighten();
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
		if (FatalityFrame >= 0 && S.Frame - FatalityFrame >= kFatalityFrames)
		{
			// the kill has played: the round (and the match) is over; the winner's name comes on its shot
			FatalityFrame = -1;
			const bool bMatch = Won[FatalityBy] + 1 >= RoundsToWin;
			if (!bMatch)
			{
				SayWinner(FatalityBy, S, 3.f);
			}
			EndRound(FatalityBy, ESDFinishKind::Fatality, bMatch ? kKillAfter : 3.5f);
			break;
		}
		if (TimeLeft <= 0.f && bRunning)
		{
			Host->SetFightPaused(true);
			Say(ESDAnnounceStyle::Plain, TEXT("TIME"), 2.f, TEXT("Time"));
			const int32 H0 = S.Fighters[0].Health, H1 = S.Fighters[1].Health;
			EndRound(H0 == H1 ? -1 : (H0 > H1 ? 0 : 1), ESDFinishKind::TimeOver, 2.5f);
		}
		break;
	}

	case EPhase::RoundOver:
		if (PhaseTime >= Wait && FatalityFrame < 0)
		{
			const int32 Leader = Won[0] >= RoundsToWin ? 0 : (Won[1] >= RoundsToWin ? 1 : -1);
			if (Leader >= 0)
			{
				MatchWinner = Leader;
				Phase = EPhase::MatchOver;
				PhaseTime = 0.f;
				StartVictory(Leader, S);
			}
			else
			{
				++Round;
				StartIntro(true);
			}
		}
		break;

	case EPhase::MatchOver:
		if (bVictory)
		{
			// "<NAME> WINS" as the winner comes to its last pose, on the picture itself (not on the board
			// behind the fighters); then a moment on it
			if (!bPlate && Host->IsVictoryPosed())
			{
				bPlate = true;
				PlateTime = 0.f;
				FSDAnnouncement Call;
				Call.Style = ESDAnnounceStyle::Plate;
				Call.Big = S.Fighters[MatchWinner].Id.ToUpper();
				Call.Small = TEXT("WINS");
				Call.Seconds = 60.f;   // (up until the screen cuts away)
				Call.Voice = TEXT("Wins");
				if (Hud)
				{
					Hud->Announce(Call);
				}
			}
			PlateTime += bPlate ? DeltaSeconds : 0.f;
			const bool bDone = (bPlate && PlateTime >= kPlateFor) || !Host->IsVictoryShotOn() || PhaseTime >= kVictoryAtMost;
			if (!bDone)
			{
				break;
			}
		}
		else if (PhaseTime < MatchHold)
		{
			break;
		}
		FinishMatch();
		break;
	}
}

void USDRoundManager::StartVictory(int32 Winner, const FSDFightStatus& S)
{
	bPlate = false;
	PlateTime = 0.f;
	Host->PlayVictoryShot(Winner);
	bVictory = Host->IsVictoryShotOn();
	if (!bVictory)
	{
		// no shot to show: the winner's name on the dark stage, as a round's end has it
		MatchHold = bSaidWinner ? 1.f : 3.5f;
		if (!bSaidWinner)
		{
			SayWinner(Winner, S, 3.f);
		}
		return;
	}
	// a cut to the winner alone: no words, no bars, the stage dark (the shot brings its own lights)
	if (Board && Board->IsOn())
	{
		Board->Hush();
	}
	if (Hud)
	{
		Hud->Hush();
		Hud->ShowBars(false);
	}
	Darken(false, false);
}

void USDRoundManager::FinishMatch()
{
	if (FPackageName::DoesPackageExist(USDGameInstance::MapOf(ESDScreen::Result)))
	{
		FSDMatchResult Result;
		Result.Winner = MatchWinner;
		Result.RoundsWon[0] = Won[0];
		Result.RoundsWon[1] = Won[1];
		Result.Finish = LastFinish;
		Result.MaxCombo[0] = MaxCombo[0];
		Result.MaxCombo[1] = MaxCombo[1];
		Result.Seconds = MatchSeconds;
		End();
		Host->EndMatch(Result);
		return;
	}
	// no result screen yet: a new match
	Round = 1;
	Won[0] = Won[1] = 0;
	MaxCombo[0] = MaxCombo[1] = 0;
	MatchSeconds = 0.f;
	bVictory = bPlate = false;
	if (Hud)
	{
		Hud->Hush();
		Hud->ShowBars(true);
	}
	ShowRounds();
	StartIntro(true);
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
		// EXECUTION goes the moment the kill starts (the kill's own cuts take over); its word comes once
		// the kill has played (Tick), the stage still black; a kill on a body left dazed after a round was
		// already decided just holds the next round back until it is over
		if (Board && Board->IsOn())
		{
			Board->Hush();
		}
		else if (Hud)
		{
			Hud->Hush();
		}
		FatalityFrame = Status.Frame;
		FatalityBy = E.Attacker;
		if (Phase == EPhase::RoundOver)
		{
			Wait = FMath::Max(Wait, PhaseTime + kFatalityFrames / 60.f / 0.55f + 1.f);
			FatalityFrame = -1;
		}
		return;
	}
	if (Phase != EPhase::Fight)
	{
		return;
	}
	if (E.Type == ESDFightEventType::FinishHim)
	{
		if (Won[E.Attacker] + 1 >= RoundsToWin)
		{
			bFinishing = true;
			Darken();
			// (up till the kill starts, or till the body falls by itself: FinishHimState's 7 s)
			Say(ESDAnnounceStyle::Fate, TEXT("EXECUTION"), 7.5f, TEXT("Execution"));
		}
		else
		{
			SayWinner(E.Attacker, Status, 2.5f);
			EndRound(E.Attacker, ESDFinishKind::KO, 3.5f);
		}
		return;
	}
	if (E.Type == ESDFightEventType::KO)
	{
		// the blow that wins the match: no words (EXECUTION gone too); the winner's shot comes a moment later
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
		EndRound(E.Attacker, ESDFinishKind::KO, bMatch ? kVictoryAfter : 4.f);
	}
}
