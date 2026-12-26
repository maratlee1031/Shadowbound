#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDFightSounds.generated.h"

class FSDPreload;
class USDFightCamera;
class USDFightFx;

// What a fight sounds like: the blows and the guards as the fight tells of them (a FightListener: the Observer pattern),
// and what is only to be seen on the bodies: a limb swung, a foot put down, a landing, a body falling, a fighter
// vanishing. The fighters are silent but for the last cry: shouting at every blow took one out of the fight. It only says what is heard and when; USDSounds plays it.
UCLASS()
class USDFightSounds : public USDFightPart, public sd::fight::FightListener
{
	GENERATED_BODY()

public:
	void Begin(const TArray<TObjectPtr<ASDFighterActor>>& InFighters, const FString& Left, const FString& Right, USDFightFx* InEffects, USDFightCamera* InCamera);
	void WantAll(FSDPreload& Preload) const;
	// the stage is to be seen: its own music (a story fight may have another)
	void StartMusic(const FString& StageId);
	void MusicAgain() { bMusic = false; }   // (something else was played over it)
	virtual void Watch(const sd::fight::Fight& InFight) override;
	virtual void onFightEvent(const sd::fight::FightEvent& E) override;
	// a frame of the fight has been shown: what the two began to do in it
	void NoteFrame();
	// a picture: how the bodies moved
	void Advance(float DeltaSeconds);

private:
	static constexpr int32 kSwingEarly = 5;         // frames before the blow lands that its limb is heard coming
	static constexpr double kFootDown = 3.5;        // cm from its lowest a foot is down again ...
	static constexpr double kFootUp = 7.0;          // ... and has been up
	static constexpr double kHipsDown = 34.0;       // cm off the floor of the hips of a body that lies ...
	static constexpr double kHipsUp = 55.0;         // ... and of one that does not
	static constexpr float kFallSpeed = 60.f;       // cm a second it comes down at least (else it lay down)

	struct FBody
	{
		FString Id;
		bool bSwung = false, bHidden = false, bAir = false, bGrabbing = false;
		int32 Boosts = 0;
		double Hips = 100.0;
		bool bHipsUp = true;
		double Foot[2] = {0.0, 0.0}, Floor[2] = {1000.0, 1000.0};
		bool bFootUp[2] = {false, false};
		FVector At = FVector::ZeroVector;
	};
	// the music steps back for a big moment
	void Quieten(float To, float Seconds) const;
	void Swing(FBody& B, const sd::fight::Fighter& F);
	void Blow(const sd::fight::FightEvent& E);
	void Execute(const sd::fight::FightEvent& E, bool bCut);
	void LastBlow(bool bCut);
	// what struck was a blade (seen on the bodies; a move for two says nothing of it)
	bool IsCut(const sd::fight::FightEvent& E) const;

	FBody Bodies[2];
	bool bMusic = false;
	UPROPERTY(Transient)
	TObjectPtr<USDFightFx> Effects;
	UPROPERTY(Transient)
	TObjectPtr<USDFightCamera> Camera;
};
