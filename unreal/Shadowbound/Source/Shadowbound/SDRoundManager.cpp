#include "SDRoundManager.h"
#include "SDSounds.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include "SDControls.h"
#include "SDFateStage.h"
#include "SDFightHUDWidget.h"
#include "SDGauntlet.h"
#include "SDGauntletCard.h"
#include "SDOnline.h"
#include "SDStoryMode.h"
#include "SDStoryReel.h"
#include "SDStoryTalk.h"
#include "SDWordBoard.h"

namespace
{
	constexpr float kBlackBetween = 0.15f;   // the gauntlet: the black between the rival's picture and the fight
	constexpr float kRoundWordFor = 1.3f;    // "ROUND n" stays this long
	constexpr float kFightEarly = 0.5f;      // FIGHT comes this long before that is over: the word fades by then
	constexpr float kFightWordFor = 1.1f;    // "FIGHT" is up this long
	// a round won: its last picture stays a moment, then the winner alone, its name beside it (USDWinShot), up
	constexpr float kLastPictureFor = 1.0f;
	constexpr float kTimeWordFor = 2.1f;
	// out of the dark, into which the picture before it goes down
	constexpr float kSink = 0.6f;
	constexpr float kWinnerFor = 3.9f;
	constexpr float kWordsAfter = 0.9f;      // its name comes so long after it
	constexpr float kGlideMore = 0.4f;       // ... and so much later when the picture first has to come there out of an execution's film
	constexpr float kBlowFor = 0.3f;         // the blow that all but beats the hero is seen so long before it awakens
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
	RoundSeconds = Seconds > 0 ? float(FMath::Max(10, Seconds)) : 0.f;   // (0: no clock)
	Host->SetAutoRestart(false);
	Host->SetRoundLength(FMath::RoundToInt(RoundSeconds * 60.f));
	Host->AddFightObserver(this);
	Round = 1;
	Won[0] = Won[1] = 0;
	bOpened = false;
	ShowRounds();
	StartIntro(false);   // the host has already set up the first round
}

void USDRoundManager::End()
{
	for (TObjectPtr<ASDStoryReel>* One : {&Reel, &Cue})
	{
		if (*One)
		{
			(*One)->Close();
			*One = nullptr;
		}
	}
	if (Talk)
	{
		Talk->Close();
		Talk = nullptr;
	}
	if (Card)
	{
		Card->RemoveFromParent();
		Card = nullptr;
	}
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
		Host->SetRoundLength(0);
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

bool USDRoundManager::StartReel(bool bAfter)
{
	USDStoryMode* Solo = USDStoryMode::Get(Hud);
	const sd::story::StoryFight* F = Solo && Solo->IsOn() ? Solo->Fight() : nullptr;
	if (!F || !Hud)
	{
		return false;
	}
	const ESDStoryQuestion Ask = bAfter ? (Solo->IsParting() ? ESDStoryQuestion::Way : ESDStoryQuestion::None)
		: Solo->OffersHelp() ? ESDStoryQuestion::Help : ESDStoryQuestion::None;
	FString Films = Solo->SkipsFilm() && !bAfter ? FString() : Solo->FilmsOf(bAfter ? F->afterFilm : F->film);
	FParse::Value(FCommandLine::Get(), TEXT("sdreel="), Films);   // (testing: these films instead, and no fight after them)
	if (Films.IsEmpty() && Ask == ESDStoryQuestion::None)
	{
		return false;
	}
	Host->StandAside(true);
	Hud->Hush();
	Hud->SetVisibility(ESlateVisibility::Collapsed);
	Reel = ASDStoryReel::Play(Hud->GetWorld(), Films, Ask, Host->StageAperture(), Host->StageLamps());
	if (FString Test; !bAfter && !Solo->IsScene() && !FParse::Value(FCommandLine::Get(), TEXT("sdreel="), Test))
	{
		Reel->SetReason(UTF8_TO_TCHAR((F->rule.empty() ? F->why : F->rule).c_str()));   // (a rule must be known, more than the reason)
	}
	return true;
}

void USDRoundManager::EndReel()
{
	if (Reel->Answer() >= 0)
	{
		USDStoryMode* Solo = USDStoryMode::Get(Hud);
		if (Phase == EPhase::Intro)
		{
			if (Reel->Answer() == 0)
			{
				Solo->TakeHelp();
				Host->TakeTerms();
			}
		}
		else
		{
			Solo->TakeWay(Reel->Answer());
		}
	}
	Reel->Close();
	Reel = nullptr;
	if (Phase != EPhase::MatchOver)   // (after a fight the next thing is another map: the fight does not come back for a moment)
	{
		Host->StandAside(false);
		Hud->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
}

void USDRoundManager::CutToReel()
{
	Host->SetFightPaused(true);
	Lighten();
	if (Board && Board->IsOn())
	{
		Board->Hush();
	}
	Hud->Hush();
	Hud->SetVisibility(ESlateVisibility::Collapsed);
	Host->StandAside(true);
	Reel = Cue;
	Cue = nullptr;
	Reel->Go();
	if (USDStoryMode::Get(Hud)->IsLost())
	{
		MatchWinner = 1;
		Phase = EPhase::MatchOver;
		PhaseTime = 0.f;
	}
}

void USDRoundManager::CloseMatch(int32 Winner)
{
	MatchWinner = Winner;
	Phase = EPhase::MatchOver;
	PhaseTime = 0.f;
	if (Winner != 0 || (!StartReel(true) && !StartTalk(true)))
	{
		FinishMatch();
	}
}

bool USDRoundManager::IsStoryFight() const
{
	const USDStoryMode* Solo = USDStoryMode::Get(Hud);
	return Solo && Solo->IsOn() && Solo->Fight();
}

bool USDRoundManager::StartTalk(bool bAfter)
{
	const USDStoryMode* Solo = USDStoryMode::Get(Hud);
	if (!Solo || !Solo->IsOn() || !Hud)
	{
		return false;
	}
	const FSDFightStatus S = Host->GetFightStatus();
	TArray<FSDTalkBeat> Beats;
	if (const sd::story::StoryFight* F = Solo->Fight())
	{
		for (const sd::story::Line& L : bAfter ? F->after : F->before)
		{
			FSDTalkBeat B;
			B.Who = L.who == sd::story::Line::Who::Hero ? 0 : L.who == sd::story::Line::Who::Rival ? 1 : -1;
			B.Name = B.Who < 0 ? FString() : S.Fighters[B.Who].Name;
			B.Text = UTF8_TO_TCHAR(L.text.c_str());
			Beats.Add(B);
		}
		if (!bAfter)
		{
			FSDTalkBeat Card;
			Card.bCard = true;
			Card.Who = 1;
			Card.Name = UTF8_TO_TCHAR(F->title.c_str());
			const std::string& Say = F->rule.empty() ? F->why : F->rule;   // (a rule must be known, more than the reason)
			Card.Text = Say.empty() ? FString(TEXT("No special rules.")) : FString(UTF8_TO_TCHAR(Say.c_str()));
			Card.Met = Solo->Progress().starsOf(F->id);
			for (const sd::story::Goal& Goal : F->goals)
			{
				Card.Goals.Add(UTF8_TO_TCHAR(Goal.text().c_str()));
			}
			Beats.Add(Card);
		}
	}
	Talk = Beats.Num() ? USDStoryTalk::Show(Hud->GetOwningPlayer(), Host, Beats) : nullptr;
	if (USDSounds* Sounds = Talk ? USDSounds::Get(Hud) : nullptr)
	{
		Sounds->Duck(0.4f);
	}
	if (Talk)
	{
		Hud->Hush();   // (the winner's name gone before the first line is written over it)
	}
	return Talk != nullptr;
}

void USDRoundManager::ShowWinner(int32 Winner)
{
	Lighten();
	if (Board && Board->IsOn())
	{
		Board->Hush();
	}
	Host->PlayWinShot(Winner);
	bWinner = true;
}

void USDRoundManager::SayWinner(const FSDFighterStatus& Winner, bool bRight)
{
	// not hit once all round
	const bool bFlawless = Winner.Health >= Winner.MaxHealth;
	Say(ESDAnnounceStyle::Winner, Winner.Name.ToUpper(), kWinnerFor - kWordsAfter, TEXT("Wins"), bRight ? TEXT("RIGHT") : TEXT("LEFT"),
		bFlawless ? TEXT("UNTOUCHED") : FString(), true);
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
		Stage->Begin(Hud->GetWorld(), bFightersToo, bLamps, Host->StageLamps());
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
		++Replays;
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
	bWinner = bWinnerSaid = bGlides = false;
	bAwake = false;
	Beaten = 0.f;
	if (Hud)
	{
		Hud->SetClock(RoundSeconds > 0.f ? FMath::CeilToInt(TimeLeft) : -1, FMath::RoundToInt(RoundSeconds));
	}
	Host->PlayIntroShot(false);
	// the match's first round: the two fighters shown first (as soon as the stage is ready), its ROUND after them, over
	// the fight's view
	bOpening = !bOpened;
	bOpened = true;
	if (bOpening)
	{
		Host->HoldBlack(true);
		bWaiting = true;
		return;
	}
	SayRound(true);
}

void USDRoundManager::SayRound(bool bOnBlack)
{
	// on black the stage is drawn behind it meanwhile, so it is ready (all loaded, its light settled) when the fight's
	// view comes up
	Lighten();
	if (bOnBlack)
	{
		Host->HoldBlack(true);
	}
	PhaseTime = 0.f;
	if (const USDGauntlet* Gauntlet = USDGauntlet::Get(Hud); Gauntlet && Gauntlet->IsOn())
	{
		PhaseTime = kRoundWordFor - kBlackBetween;   // (which rival it is has been said beside its picture)
		return;
	}
	// both one round from the match: FINAL over ROUND; otherwise ROUND over the number
	const bool bFinal = RoundsToWin > 1 && Won[0] == RoundsToWin - 1 && Won[1] == RoundsToWin - 1;
	Say(ESDAnnounceStyle::Round, bFinal ? TEXT("ROUND") : FString::FromInt(Round), kRoundWordFor, FString::Printf(TEXT("Round%d"), Round),
		bFinal ? TEXT("FINAL") : TEXT("ROUND"), bOnBlack ? FString() : FString(TEXT("STAGE")), true);
}

void USDRoundManager::OnRoundStarted(const FSDFightStatus& Status)
{
	// the fight was started again from outside (the R key): the same round, from its words
	if (!bStarting && Phase != EPhase::Intro && Phase != EPhase::MatchOver)
	{
		StartIntro(false);
	}
	LastFrame = Status.RunFrames;
}

void USDRoundManager::EndRound(int32 InWinner, ESDFinishKind Kind, float InWait)
{
	if (InWinner >= 0)
	{
		++Won[InWinner];
	}
	else if (Won[0] + 1 < RoundsToWin && Won[1] + 1 < RoundsToWin)
	{
		// a draw counts as a round for both. One that would decide the match for both is fought again instead
		++Won[0];
		++Won[1];
	}
	if (Kind == ESDFinishKind::TimeOver)
	{
		Darken();   // TIME is said on the dark stage
	}
	RoundWinner = InWinner;
	LastFinish = Kind;
	{
		const FSDFightStatus S = Host->GetFightStatus();
		UE_LOG(LogTemp, Log, TEXT("[SD] round over: winner %d, health %d %d, meter %d %d, frame %d"), InWinner, S.Fighters[0].Health, S.Fighters[1].Health,
			S.Fighters[0].Meter, S.Fighters[1].Meter, S.Frame);
	}
	if (USDStoryMode* Solo = USDStoryMode::Get(Hud); Solo && Solo->IsOn())
	{
		Solo->EndRound(InWinner);
	}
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
		Hud->StepAside(Phase == EPhase::Intro || ExecutionBy >= 0 || bKilled || bWinner || (Board && Board->IsSaying()));
	}
	if (Talk)
	{
		const FSDControls& Controls = FSDControls::Get();
		for (const ESDMenuInput Input : {ESDMenuInput::Confirm, ESDMenuInput::Back})
		{
			if (Controls.Menu(0, Input) && Talk->OnMenuInput(0, Input))
			{
				USDSounds::Play(Hud, TEXT("ui_page"));
			}
		}
	}
	const FSDFightStatus S = Host->GetFightStatus();
	switch (Phase)
	{
	case EPhase::Intro:
		if (bOpening)
		{
			if (bWaiting)
			{
				if (!Host->IsStageReady())
				{
					break;
				}
				if (const USDStoryMode* Solo = USDStoryMode::Get(Hud); Solo && Solo->IsOwed())
				{
					bWaiting = bOpening = false;
					Host->HoldBlack(false);
					MatchWinner = 1;
					Phase = EPhase::MatchOver;
					if (!StartReel(true))
					{
						FinishMatch();
					}
					break;
				}
				if (const USDStoryMode* Solo = USDStoryMode::Get(Hud); IsStoryFight() && (Solo->IsLost() || !Solo->Fight()->midFilm.empty()))
				{
					// the film the fight cuts to is made ready now, behind the same black
					if (!Cue)
					{
						Cue = ASDStoryReel::Play(Hud->GetWorld(), Solo->FilmsOf(Solo->IsLost() ? Solo->Fight()->afterFilm : Solo->Fight()->midFilm),
							Solo->IsLost() && Solo->IsParting() ? ESDStoryQuestion::Way : ESDStoryQuestion::None, Host->StageAperture(), Host->StageLamps(), true);
					}
					if (!Cue->IsReady())
					{
						break;
					}
				}
				// (online: the opening plays on both computers at once)
				if (!USDOnline::Together(Hud, kGateOpening))
				{
					break;
				}
				bWaiting = false;
				Host->HoldBlack(false);
				if (Card = USDGauntletCard::Show(Hud ? Hud->GetOwningPlayer() : nullptr, Host); Card)
				{
					Host->PlayWinShot(1);   // (the rival alone, its powers coming up on it)
				}
				else if (!StartReel(false) && !StartTalk(false))
				{
					Host->PlayIntroShot(true);
				}
			}
			if (Reel)   // the story's film first
			{
				if (!Reel->IsDone())
				{
					break;
				}
				EndReel();
				if (FString Test; FParse::Value(FCommandLine::Get(), TEXT("sdreel="), Test))
				{
					FPlatformMisc::RequestExit(false, TEXT("SD film shown"));
				}
				if (const USDStoryMode* Solo = USDStoryMode::Get(Hud); Solo->IsScene())   // (there is nobody to fight)
				{
					MatchWinner = 0;
					Hud->SetVisibility(ESlateVisibility::Collapsed);
					Host->StandAside(true);
					FinishMatch();
					break;
				}
				Host->PlayWinShot(-1);
				Host->SkipMeeting();
				bOpening = false;
				SayRound(true);
				break;
			}
			if (Card)
			{
				const FSDControls& Controls = FSDControls::Get();
				if (Controls.Menu(0, ESDMenuInput::Confirm))
				{
					Card->OnMenuInput(0, ESDMenuInput::Confirm);
				}
				if (!Card->IsDone())
				{
					break;
				}
				Card->RemoveFromParent();
				Card = nullptr;
				Host->PlayWinShot(-1);
				Host->SkipMeeting();
				bOpening = false;
				SayRound(true);
				break;
			}
			if (Talk)   // a story fight opens with what the two have to say, not with their names
			{
				if (!Talk->IsDone())
				{
					break;
				}
				Talk->Close();
				Talk = nullptr;
				if (USDSounds* Sounds = USDSounds::Get(Hud))
				{
					Sounds->Duck(1.f);
				}
				Host->PlayWinShot(-1);
				Host->SkipMeeting();
				bOpening = false;
				SayRound(true);
				break;
			}
			// (whoever has seen it presses on)
			const FSDControls& Controls = FSDControls::Get();
			if (USDOnline::SkipTogether(Hud, kGateOpening, Controls.Menu(0, ESDMenuInput::Confirm) || Controls.Menu(1, ESDMenuInput::Confirm)))
			{
				Host->PlayIntroShot(false);
			}
			// each one's name, for as long as the shot is on it
			float FaceLeft = 0.f;
			const int32 Face = Host->GetIntroFace(FaceLeft);
			if (Face != NamedFace && Face >= 0)
			{
				Say(ESDAnnounceStyle::Name, S.Fighters[Face].Name.ToUpper(), FaceLeft, FString(), Face == 1 ? TEXT("RIGHT") : TEXT("LEFT"), FString(), true);
			}
			NamedFace = Face;
			if (!Host->IsIntroShotOn())
			{
				bOpening = false;
				NamedFace = -1;
				bShot = true;
				SayRound(false);
			}
			break;
		}
		if (!bShot)
		{
			// ROUND has gone: the fight's view comes up out of the black
			// (the black stays on until the stage is ready)
			if (PhaseTime >= kRoundWordFor && Host->IsStageReady() && USDOnline::Together(Hud, GateOfRound()))
			{
				bShot = true;
				Host->HoldBlack(false);
				Host->PlayIntroShot(true);
			}
			break;
		}
		if (!Host->IsIntroShotOn() && !bSaidFight && PhaseTime >= kRoundWordFor - kFightEarly && USDOnline::Together(Hud, GateOfFight()))
		{
			bSaidFight = true;
			Say(ESDAnnounceStyle::Fight, TEXT("FIGHT"), kFightWordFor, TEXT("Fight"), FString(), FString(), true);
			// (the two stand ready; nobody moves before the word has gone and the bars are there)
			Host->SetFightPaused(false);
			Host->HoldInputs(true);
			bHeld = true;
			Phase = EPhase::Fight;
			PhaseTime = 0.f;
			LastFrame = S.RunFrames;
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
		const int32 Frames = FMath::Max(0, S.RunFrames - LastFrame);
		LastFrame = S.RunFrames;
		if (Reel)   // the film in the middle of the fight
		{
			if (Reel->IsDone())
			{
				EndReel();
				bAwake = true;
				Host->Awaken();
				Host->SetFightPaused(false);
			}
			break;
		}
		if (Cue)
		{
			// struck down out of nowhere (the film is there before the body has come to rest), or as good as beaten
			// (or knocked out, where nobody executes the hero: FightTerms::doom)
			Beaten = S.bWakes || (ExecutionBy < 0 && S.Winner == 1) ? Beaten + DeltaSeconds : 0.f;
			if ((ExecutionBy == 1 && S.bStruckDown) || Beaten >= kBlowFor || (RoundSeconds > 0.f && S.RunFrames / 60.f >= RoundSeconds))
			{
				ExecutionBy = -1;
				CutToReel();
				break;
			}
		}
		if (bFinishing && ExecutionBy < 0 && S.Winner < 0 && !S.Fighters[0].bDazed && !S.Fighters[1].bDazed)
		{
			// struck down, and up again: it was not to be executed (FightTerms::mercy)
			bFinishing = false;
			if (Board && Board->IsOn())
			{
				Board->Hush();
			}
			else if (Hud)
			{
				Hud->Hush();
			}
			Lighten();
		}
		const bool bRunning = S.Winner < 0 && !S.Fighters[0].bDazed && !S.Fighters[1].bDazed && !bFinishing;
		if (bRunning)
		{
			TimeLeft = FMath::Max(0.f, RoundSeconds - S.RunFrames / 60.f);
			MatchSeconds += Frames / 60.f;
		}
		if (Hud)
		{
			Hud->SetClock(RoundSeconds > 0.f ? FMath::CeilToInt(TimeLeft) : -1, FMath::RoundToInt(RoundSeconds));
		}
		if (ExecutionBy >= 0 && !S.bExecuting)
		{
			// the kill has played: its film's last picture goes straight on into the winner's (without one, it stays up a moment)
			Host->SetFightPaused(true);
			bKilled = true;
			const int32 Killer = ExecutionBy;
			ExecutionBy = -1;
			bGlides = S.bFilmed;
			EndRound(Killer, ESDFinishKind::Fatality, bGlides ? 0.f : kLastPictureFor);
			break;
		}
		if (RoundSeconds > 0.f && TimeLeft <= 0.f && bRunning)
		{
			Host->SetFightPaused(true);
			Say(ESDAnnounceStyle::Plain, TEXT("TIME"), 2.f, TEXT("Time"));
			// whoever has more of its own health left (they do not all start with the same)
			const int32 H0 = S.Fighters[0].Health * S.Fighters[1].MaxHealth, H1 = S.Fighters[1].Health * S.Fighters[0].MaxHealth;
			EndRound(H0 == H1 ? -1 : (H0 > H1 ? 0 : 1), ESDFinishKind::TimeOver, kTimeWordFor);
		}
		break;
	}

	case EPhase::RoundOver:
	{
		if (!bWinner)
		{
			if (PhaseTime < Wait)
			{
				if (RoundWinner >= 0 && !bAwake)
				{
					Host->SinkPicture((PhaseTime - (Wait - kSink)) / kSink);
				}
				break;
			}
			if (bAwake && RoundWinner == 0)   // (the one blow, and the story goes on)
			{
				CloseMatch(0);
				break;
			}
			// the last picture has been seen: the winner, or that there is none
			PhaseTime = 0.f;
			Wait = kWinnerFor + (bGlides ? kGlideMore : 0.f);
			if (RoundWinner >= 0)
			{
				ShowWinner(RoundWinner);
			}
			else
			{
				Say(ESDAnnounceStyle::Plain, TEXT("DRAW"), 2.2f, FString());
				bWinner = bWinnerSaid = true;
			}
			break;
		}
		if (!bWinnerSaid && PhaseTime >= kWordsAfter + (bGlides ? kGlideMore : 0.f))
		{
			bWinnerSaid = true;
			SayWinner(S.Fighters[RoundWinner], RoundWinner == 1);
		}
		// (whoever has seen it presses on)
		const FSDControls& Controls = FSDControls::Get();
		if (USDOnline::SkipTogether(Hud, GateOfFight(), PhaseTime >= 0.6f && (Controls.Menu(0, ESDMenuInput::Confirm) || Controls.Menu(1, ESDMenuInput::Confirm))) && PhaseTime < Wait)
		{
			PhaseTime = Wait;
			if (Hud)
			{
				Hud->Hush();
			}
		}
		if (PhaseTime >= Wait)
		{
			const int32 Leader = Won[0] >= RoundsToWin ? 0 : (Won[1] >= RoundsToWin ? 1 : -1);
			if (Leader >= 0)
			{
				CloseMatch(Leader);
			}
			else
			{
				++Round;
				StartIntro(true);
			}
		}
		break;
	}

	case EPhase::MatchOver:
		if (Reel && Reel->IsDone())
		{
			EndReel();
			FinishMatch();
			break;
		}
		if (Talk && Talk->IsDone())
		{
			Talk->Close();
			Talk = nullptr;
			Host->PlayWinShot(MatchWinner);
			FinishMatch();
		}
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
	if (Phase != EPhase::Fight || (Cue && USDStoryMode::Get(Hud)->IsLost()))   // (nobody is knocked out where nobody can win: Tick)
	{
		return;
	}
	if (E.Type == ESDFightEventType::FinishHim)
	{
		bFinishing = true;
		if (IsStoryFight())
		{
			return;
		}
		Darken();
		// (up till the kill starts, or till the body falls by itself: FinishHimState's 7 s)
		Say(ESDAnnounceStyle::Fate, TEXT("EXECUTION"), 7.5f, TEXT("Execution"));
		return;
	}
	if (E.Type == ESDFightEventType::KO)
	{
		// knocked out (nobody executed it, or the winner has no execution): the words go
		if (Board && Board->IsOn())
		{
			Board->Hush();
		}
		else if (Hud)
		{
			Hud->Hush();
		}
		EndRound(E.Attacker, ESDFinishKind::KO, 2.f * kLastPictureFor);
	}
}
