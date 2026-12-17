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

// Runs a match as rounds (best of three by default), MK style:
//   ROUND n ... FIGHT: the fight is frozen for the words, then goes. ROUND is said on black alone (no
//   stage, no fighters); then each fighter's face fills the picture in turn, lit by one light on the dark
//   stage, its name huge in red behind it, and the stage comes back as the camera pulls out to the fight's view (ISDFightHost::PlayIntroShot);
//   then FIGHT is said.
//   The other calls (WINS, TIME, EXECUTION) are said on a black stage, only the fighters lit (USDFateStage).
//   The clock runs down while both fighters can still fight; it stops at EXECUTION.
//   Every round ends with an execution: a fighter brought to no health stands dazed, the announcer calls
//   EXECUTION (the stage goes dark, USDFateStage) and the round is over once the other one's kill has played,
//   or when the dazed one drops by itself. A winner with no execution of its own knocks it out instead. The
//   end of a round that does not decide the match shows who won it ("MURDOCK WINS").
//   Time over: the fighter with more health wins the round (equal health: nobody, the round is replayed).
//   The deciding round is called FINAL ROUND; a round won without being hit is a FLAWLESS VICTORY.
//   When a fighter has won enough rounds (MK1): no words at the last blow; a moment later a cut to the
//   winner alone, close, playing its victory, the bars gone; "<NAME> WINS" on a dark plate low in the
//   picture as it comes to its last pose; then the result screen (or, while there is no result screen
//   yet, a new match).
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
	enum class EPhase : uint8 { Intro, Fight, RoundOver, MatchOver };

	void StartIntro(bool bNewRound);
	void EndRound(int32 RoundWinner, ESDFinishKind Kind, float Wait);
	void ShowRounds();
	// the stage goes black but for the fighters (bFightersToo: them too) while words are up (USDFateStage),
	// and comes back. bLamps: the stage's own lights on the fighters (not for the faces before a round)
	void Darken(bool bFightersToo = false, bool bLamps = true);
	void Lighten();
	void Say(ESDAnnounceStyle Style, const FString& Big, float Seconds, const FString& Voice, const FString& Small = FString(),
		const FString& Note = FString());
	// shows a call: on the board behind the fighters, or on the HUD
	void Announce(const FSDAnnouncement& Call);
	// "<NAME> WINS" for fighter Winner (nothing for -1, a drawn round)
	void SayWinner(int32 Winner, const FSDFightStatus& Status, float Seconds);
	// "ROUND n" (or "FINAL ROUND"), on the black stage
	void SayRound();
	// the match won, MK1's end: a cut to the winner alone (ISDFightHost::PlayVictoryShot), the bars gone, and
	// "<NAME> WINS" on a plate under its last pose (MatchOver); without the shot, the name on the dark stage
	void StartVictory(int32 Winner, const FSDFightStatus& Status);
	// the match's result to the host, for the result screen (or, while there is none, a new match)
	void FinishMatch();

	ISDFightHost* Host = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<USDFightHUDWidget> Hud;
	UPROPERTY(Transient)
	TObjectPtr<USDFateStage> Stage;     // the black stage the calls are said on
	UPROPERTY(Transient)
	TObjectPtr<USDWordBoard> Board;     // the calls, standing in the world behind the fighters

	int32 RoundsToWin = 2;
	float RoundSeconds = 90.f;
	int32 Round = 1;
	int32 Won[2] = {0, 0};
	EPhase Phase = EPhase::Intro;
	float PhaseTime = 0.f;      // seconds in this phase
	float Wait = 0.f;           // RoundOver: seconds before the next round
	float TimeLeft = 90.f;      // the round's clock
	int32 LastFrame = 0;        // the fight frame the clock last counted to
	bool bSaidFight = false;
	bool bShot = false;         // Intro: ROUND has gone and the camera's opening shot has begun
	bool bOpening = false;      // Intro: the match's opening shot of the two fighters, before its first ROUND
	bool bOpened = false;       // the opening has been shown this match
	int32 NamedFace = -1;       // Intro: whose face its name was last said behind
	bool bStarting = false;     // inside our own StartRound call
	bool bFinishing = false;    // EXECUTION was called: waiting for it
	bool bSaidWinner = false;   // this round's winner has been shown
	float MatchHold = 3.5f;     // seconds the match's end stays up before the result
	int32 FatalityFrame = -1;   // the fight frame the execution began, until it has played ...
	int32 FatalityFrames = 0;   // ... so many frames later
	int32 FatalityBy = 0;
	ESDFinishKind LastFinish = ESDFinishKind::KO;
	int32 MaxCombo[2] = {0, 0};
	float MatchSeconds = 0.f;
	int32 MatchWinner = -1;
	bool bVictory = false;      // MatchOver: the winner's shot is on
	bool bPlate = false;        // ... and "<NAME> WINS" is up under its last pose
	float PlateTime = 0.f;      // seconds it has been up
	bool bEnded = false;
};
