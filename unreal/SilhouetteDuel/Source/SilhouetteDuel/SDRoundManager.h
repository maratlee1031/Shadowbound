#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SDFightInterfaces.h"
#include "SDGameInstance.h"
#include "SDRoundManager.generated.h"

class USDFightHUDWidget;

// Runs a match as rounds (best of three by default), MK style:
//   ROUND n ... FIGHT: the fight is frozen for the words, then goes.
//   The clock runs down while both fighters can still fight; it stops at SEAL THEIR FATE.
//   A knockout wins the round. In a round that would not end the match, a fighter brought to no health
//   is simply knocked out; in the round that would, the announcer calls SEAL THEIR FATE and the round
//   ends with the finishing blow or a fatality (FATALITY, once the kill has played). A round's end shows
//   who won it ("FRANK WINS").
//   Time over: the fighter with more health wins the round (equal health: nobody, the round is replayed).
//   When a fighter has won enough rounds: "<NAME> WINS", then the result screen (or, while there is no
//   result screen yet, a new match).
// It reaches the fight only through ISDFightHost and is told of the fight's events as an observer.
// The HUD shows what it decides (the clock, the round marks, the words).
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
	void Say(const FString& Word, const FLinearColor& Color, float Seconds, const FString& Voice);
	// "<NAME> WINS" for fighter Winner (nothing for -1, a drawn round)
	void SayWinner(int32 Winner, const FSDFightStatus& Status, float Seconds);

	ISDFightHost* Host = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<USDFightHUDWidget> Hud;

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
	bool bStarting = false;     // inside our own StartRound call
	bool bFinishing = false;    // SEAL THEIR FATE was called: waiting for the finishing blow
	bool bSaidWinner = false;   // this round's winner has been shown
	float MatchHold = 3.5f;     // seconds the match's end stays up before the result
	int32 FatalityFrame = -1;   // the fight frame a fatality began, until its word is said
	int32 FatalityBy = 0;
	ESDFinishKind LastFinish = ESDFinishKind::KO;
	int32 MaxCombo[2] = {0, 0};
	float MatchSeconds = 0.f;
	int32 MatchWinner = -1;
	bool bEnded = false;
};
