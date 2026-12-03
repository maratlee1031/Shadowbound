#include "SDRoundManager.h"

#include "Misc/PackageName.h"
#include "SDFightHUDWidget.h"

namespace
{
	constexpr float kRoundWordFor = 1.5f;    // "ROUND n" stays this long, then "FIGHT" and the fight goes
	constexpr int32 kFatalityFrames = 150;   // the kill's length in fight frames (the host's cinematic)
	const FLinearColor kWhite(0.96f, 0.88f, 0.72f);   // the words' cream
	const FLinearColor kRed(0.92f, 0.22f, 0.04f);
	const FLinearColor kGold(1.f, 0.78f, 0.25f);
}

void USDRoundManager::Begin(ISDFightHost* InHost, USDFightHUDWidget* InHud, const FSDMatchSetup& Setup)
{
	Host = InHost;
	Hud = InHud;
	RoundsToWin = FMath::Max(1, Setup.RoundsToWin);
	RoundSeconds = float(FMath::Max(10, Setup.RoundSeconds));
	Host->SetAutoRestart(false);
	Host->AddFightObserver(this);
	Round = 1;
	Won[0] = Won[1] = 0;
	ShowRounds();
	StartIntro(false);   // the host has already set up the first round
}

void USDRoundManager::End()
{
	if (Host && !bEnded)
	{
		Host->RemoveFightObserver(this);
		Host->SetFightPaused(false);
		Host->SetAutoRestart(true);
	}
	bEnded = true;
}

void USDRoundManager::Say(const FString& Word, const FLinearColor& Color, float Seconds, const FString& Voice)
{
	if (Hud)
	{
		Hud->Announce(Word, Color, Seconds, Voice);
	}
}

void USDRoundManager::SayWinner(int32 Winner, const FSDFightStatus& Status, float Seconds)
{
	if (Winner < 0 || Winner > 1)
	{
		return;
	}
	bSaidWinner = true;
	Say(Status.Fighters[Winner].Id.ToUpper() + TEXT(" WINS"), kGold, Seconds, TEXT("Wins"));
}

void USDRoundManager::ShowRounds()
{
	if (Hud)
	{
		Hud->SetRounds(Won[0], Won[1], RoundsToWin);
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
	bFinishing = false;
	bSaidWinner = false;
	FatalityFrame = -1;
	if (Hud)
	{
		Hud->SetClock(FMath::CeilToInt(TimeLeft));
	}
	Say(FString::Printf(TEXT("ROUND %d"), Round), kWhite, kRoundWordFor, FString::Printf(TEXT("Round%d"), Round));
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
	const FSDFightStatus S = Host->GetFightStatus();
	switch (Phase)
	{
	case EPhase::Intro:
		if (PhaseTime >= kRoundWordFor && !bSaidFight)
		{
			bSaidFight = true;
			Say(TEXT("FIGHT"), kRed, 0.9f, TEXT("Fight"));
			Host->SetFightPaused(false);
			Phase = EPhase::Fight;
			LastFrame = S.Frame;
		}
		break;

	case EPhase::Fight:
	{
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
			Hud->SetClock(FMath::CeilToInt(TimeLeft));
		}
		if (FatalityFrame >= 0 && S.Frame - FatalityFrame >= kFatalityFrames)
		{
			// the kill has played: its word, and the round (and the match) is over
			FatalityFrame = -1;
			Say(TEXT("FATALITY"), kRed, 3.f, TEXT("Fatality"));
			EndRound(FatalityBy, ESDFinishKind::Fatality, 3.5f);
			break;
		}
		if (TimeLeft <= 0.f && bRunning)
		{
			Host->SetFightPaused(true);
			Say(TEXT("TIME"), kWhite, 2.f, TEXT("Time"));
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
				// the winner shown already at the last blow: only a moment more
				MatchHold = bSaidWinner ? 1.f : 3.5f;
				if (!bSaidWinner)
				{
					SayWinner(Leader, S, 3.f);   // after a fatality or the time running out
				}
			}
			else
			{
				++Round;
				StartIntro(true);
			}
		}
		break;

	case EPhase::MatchOver:
		if (PhaseTime >= MatchHold)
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
			}
			else
			{
				// no result screen yet: a new match
				Round = 1;
				Won[0] = Won[1] = 0;
				MaxCombo[0] = MaxCombo[1] = 0;
				MatchSeconds = 0.f;
				ShowRounds();
				StartIntro(true);
			}
		}
		break;
	}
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
		// its word comes once the kill has played (Tick); a kill on a body left dazed after a round was
		// already decided just holds the next round back until it is over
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
			Say(TEXT("SEAL THEIR FATE"), kRed, 3.f, TEXT("SealTheirFate"));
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
		SayWinner(E.Attacker, Status, 3.f);
		EndRound(E.Attacker, ESDFinishKind::KO, 4.f);
	}
}
