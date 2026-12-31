#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SDFightInterfaces.h"
#include "SDAnnouncer.h"
#include "SDGameInstance.h"
#include "SDRoundManager.generated.h"

class USDFateStage;
class USDWordBoard;
class USDFightHUDWidget;
class ASDStoryReel;
class USDStoryTalk;

// Runs a match as rounds (best of three by default), MK style:
//   ROUND n ... FIGHT: the fight is frozen for the words, then goes. The match opens on each fighter in turn, on the
//   stage, its name small in the picture's corner (ISDFightHost::PlayIntroShot; Confirm skips it), then ROUND 1 over the
//   fight's view. The later rounds' ROUND is said on black, and the view comes up out of it. Then FIGHT is said. Nobody can move, the computer neither, until it has gone and the bars are there.
//   The other calls (WINS, TIME, EXECUTION) are said on a black stage, only the fighters lit (USDFateStage).
//   The clock runs down while both fighters can still fight; it stops at EXECUTION.
//   Every round ends with an execution: a fighter brought to no health stands dazed, the announcer calls
//   EXECUTION (the stage goes dark, USDFateStage, until the kill starts) and the round is over once the other one's kill has played,
//   or when the dazed one drops by itself. A winner with no execution of its own knocks it out instead.
//   Time over: the fighter with more health wins the round (equal health: nobody, the round is replayed).
//   The deciding round is called FINAL ROUND; a round won without being hit says UNTOUCHED.
//   The round's last picture stays a moment, then a cut to its winner alone, head and chest on its own side, and
//   "<NAME> WINS" on the other (ISDFightHost::PlayWinShot; Confirm skips it). Then the next round; when that was the
//   match, its result comes up over the winner's picture instead (ISDFightHost::EndMatch).
// It reaches the fight only through ISDFightHost and is told of the fight's events as an observer.
// The HUD shows what it decides (the clock, the round marks); the words stand behind the fighters
// (USDWordBoard), on the HUD if there is no world to put them in.
UCLASS()
class USDRoundManager : public UObject, public ISDFightObserver
{
	GENERATED_BODY()

public:
	void Begin(ISDFightHost* InHost, USDFightHUDWidget* InHud, const FSDMatchSetup& Setup);
	void End();
	void Tick(float DeltaSeconds);

	// ISDFightObserver
	virtual void OnRoundStarted(const FSDFightStatus& Status) override;
	virtual void OnFightEvent(const FSDFightEvent& Event, const FSDFightStatus& Status) override;

private:
	// online: the places in a match where the two computers wait for each other (USDOnline::Together)
	static constexpr int32 kGateOpening = 1;
	int32 GateOfRound() const { return Replays * 2 + 2; }   // its picture comes up
	int32 GateOfFight() const { return Replays * 2 + 3; }   // FIGHT is said
	enum class EPhase : uint8 { Intro, Fight, RoundOver, MatchOver };

	void StartIntro(bool bNewRound);
	void EndRound(int32 InWinner, ESDFinishKind Kind, float Wait);
	void ShowRounds();
	// the stage goes black but for the fighters (bFightersToo: them too) while words are up (USDFateStage),
	// and comes back. bLamps: the stage's own lights on the fighters (not for the faces before a round)
	void Darken(bool bFightersToo = false, bool bLamps = true);
	void Lighten();
	// bOverBlack: on the screen itself, over everything (a picture held black, and for FIGHT the fighters); the board
	// stands in the world, behind them
	void Say(ESDAnnounceStyle Style, const FString& Big, float Seconds, const FString& Voice, const FString& Small = FString(),
		const FString& Note = FString(), bool bOverBlack = false);
	// shows a call: on the board behind the fighters, or on the HUD
	void Announce(const FSDAnnouncement& Call);
	// the round's winner alone in the picture (ISDFightHost::PlayWinShot), and "<NAME> WINS" on its other side
	void ShowWinner(int32 Winner);
	void SayWinner(const FSDFighterStatus& Winner, bool bRight);
	// "ROUND n" (or "FINAL ROUND"), on black or over the fight's view
	void SayRound(bool bOnBlack);
	// a story fight: what is said before it (and its card: the rule, the goals) or after it is won
	bool StartTalk(bool bAfter);
	// ... (in the story nobody calls for an EXECUTION)
	bool IsStoryFight() const;
	// ... the films before it (and the King's offer) or after it (and the choice of the way to the end)
	bool StartReel(bool bAfter);
	void EndReel();
	// the fight cuts to the film that waits for it: the hero is struck down (a fight that cannot be won: the film after
	// it, and that was the fight), or awakens (the film in the middle of it)
	void CutToReel();
	// the match has its winner: what comes after it in the story, or the result
	void CloseMatch(int32 Winner);
	// the match's result to the host, which shows it over the last picture
	void FinishMatch();

	ISDFightHost* Host = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<USDFightHUDWidget> Hud;
	UPROPERTY(Transient)
	TObjectPtr<USDFateStage> Stage;     // the black stage the calls are said on
	UPROPERTY(Transient)
	TObjectPtr<USDWordBoard> Board;     // the calls, standing in the world behind the fighters

	UPROPERTY(Transient)
	TObjectPtr<USDStoryTalk> Talk;      // ... while it is up
	UPROPERTY(Transient)
	TObjectPtr<class USDGauntletCard> Card;   // the gauntlet: the rival and its powers, before the fight
	UPROPERTY(Transient)
	TObjectPtr<ASDStoryReel> Reel;      // the films being shown
	UPROPERTY(Transient)
	TObjectPtr<ASDStoryReel> Cue;       // the film this fight cuts to, ready from the start (CutToReel)
	float Beaten = 0.f;                 // ... and for how many seconds the hero has been ready to awaken
	bool bAwake = false;                // it has: the fight ends with one blow

	int32 RoundsToWin = 2;
	float RoundSeconds = 90.f;
	int32 Round = 1;
	int32 Replays = 0;          // rounds begun after the first one (one that nobody won is fought again)
	int32 Won[2] = {0, 0};
	EPhase Phase = EPhase::Intro;
	float PhaseTime = 0.f;      // seconds in this phase
	float Wait = 0.f;           // RoundOver: seconds the last picture stays, then the winner's
	float TimeLeft = 90.f;      // the round's clock
	int32 LastFrame = 0;        // the fight frame the clock last counted to
	bool bSaidFight = false;
	bool bHeld = false;         // Fight: FIGHT is still up, or the bars not back yet: nobody can move
	bool bShot = false;         // Intro: ROUND has gone and the camera's opening shot has begun
	bool bOpening = false;      // Intro: the match's opening shot of the two fighters, before its first ROUND
	bool bWaiting = false;      // ... which waits, black, for the stage to be ready
	bool bOpened = false;       // the opening has been shown this match
	int32 NamedFace = -1;       // Intro: whose name was said last
	bool bStarting = false;     // inside our own StartRound call
	bool bFinishing = false;    // EXECUTION was called: waiting for it
	int32 RoundWinner = -1;     // RoundOver: who won it (-1: a draw)
	bool bWinner = false;       // ... and is being shown
	bool bWinnerSaid = false;
	bool bGlides = false;       // ... out of an execution's film, without a cut
	int32 ExecutionBy = -1;     // who is executing the other, until it has played
	bool bKilled = false;       // this round ended in an execution: its last picture stays up till the next
	ESDFinishKind LastFinish = ESDFinishKind::KO;
	int32 MaxCombo[2] = {0, 0};
	float MatchSeconds = 0.f;
	int32 MatchWinner = -1;
	bool bEnded = false;
};
