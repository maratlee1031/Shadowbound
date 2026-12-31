#pragma once

#include <utility>

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDPowerFx.generated.h"

class FSDPreload;
class ASDMist;
class UParticleSystem;
class UParticleSystemComponent;
class UPointLightComponent;

// How a power (sd::fight::Power) is seen: only on the body that has it, on its hands, and where a blow lands. Thunder
// crackles along the arms once the next blow brings the bolt, and goes into the body with it; leech draws the blood of
// whoever was hit over to the one who hit (ASDBlood); a blink leaves the body's own blur where it was, and a cold light
// where it comes back. These effects are the bought packs' own (Cascade); the ground's dust, the poison, the steam and the
// embers are ASDMist's.
// It hears of the blows from the fight itself (a FightListener: the Observer pattern).
UCLASS()
class USDPowerFx : public USDFightPart, public sd::fight::FightListener
{
	GENERATED_BODY()

public:
	// a new fight, its fighters' powers already given to them
	virtual void Watch(const sd::fight::Fight& InFight) override;
	virtual void onFightEvent(const sd::fight::FightEvent& E) override;
	static void WantAll(FSDPreload& Preload);
	// each effect drawn once at At, behind the black, so that its shaders are ready; then taken off again
	void Rehearse(const FVector& At);
	void EndRehearsal();
	// bShown: the fight is what is on the screen (not an execution's film, nor the winner's shot); Speed: how fast it goes
	void Advance(float DeltaSeconds, bool bShown, double Speed);
	// how hard the ground has shaken since it was last asked
	float TakeShake() { return std::exchange(Shaken, 0.f); }
	// a fighter that has just gone, or come back, by a blink (false: not by one)
	bool NoteHidden(const sd::fight::Fighter& F, int32 Who);
	// before a fight: this fighter's power number N comes up on its body
	void Ignite(int32 Who, int32 N);

private:
	UParticleSystemComponent* Attach(const TCHAR* Path, int32 Who, FName Bone, float Scale, const FVector& Off = FVector::ZeroVector);
	UParticleSystemComponent* Burst(const TCHAR* Path, const FVector& At, const FRotator& Way, float Scale);
	void Crackle(int32 Who, bool bOn);
	// a duel's rival: whether his power is on, and what is seen of it
	void ShowTrial(float Seconds, bool bShown);
	void ShowQuake(int32 Who, const sd::fight::Trial& Rule, float Seconds);
	void ShowPoison(int32 Who, const sd::fight::Trial& Rule, float Seconds);
	void ShowHeat(int32 Who, float Hot, float Seconds, bool bArmsOnly);
	void Steam(int32 Who, float PerSecond, float Seconds);
	// dust thrown up off the floor at X, on its way by Way (cm/s)
	void Dust(double X, double Way, float Hard, int32 Count);
	// a light from within him (1: as strong as it gets)
	void Glow(int32 Who, float Strength, const FLinearColor& Colour);
	FVector OnBody(int32 Who, bool bArmsOnly = false) const;   // somewhere on it
	// so many of them now, when there are PerSecond
	static int32 Due(float& Left, float PerSecond, float Seconds);
	void Hold(TWeakObjectPtr<UParticleSystemComponent>& Fx, const TCHAR* Path, int32 Who, FName Bone, float Scale, const FVector& Off, bool bOn);
	const sd::fight::Power* PowerOf(int32 Who, const char* Id) const;
	// testing (-sdfxtry=file): the effects of that list, one after another, on the left fighter
	void Try(float DeltaSeconds);

	struct FSide
	{
		TArray<TWeakObjectPtr<UParticleSystemComponent>> Fists;   // thunder, ready
		float Lit = 0.f;                                          // (before the fight: shown for so long)
		TWeakObjectPtr<UParticleSystemComponent> Shocked;         // thunder went into it ...
		float Shock = 0.f;                                        // ... and shows for so long still
		TWeakObjectPtr<UParticleSystemComponent> Sword[2];        // the charge on his sword arm
		bool bWasUp = false, bWasShocked = false;
		double Wave = 0.0;                                        // how far the ground has shaken already
		int32 Bursts = 0;
		float DueMist = 0.f, DueFloor = 0.f, DueBlood = 0.f, DueSteam = 0.f, DueEmbers = 0.f, DueVenom = 0.f;
		float Again = 0.f;                                        // till its sound comes again
		TWeakObjectPtr<UPointLightComponent> Lamp;                // the heat in him, or the poison
		bool bSick = false;
		bool bGone = false;                                       // in a blink ...
		bool bArrives = false;                                    // ... and just back
	};
	FSide Sides[2];
	TWeakObjectPtr<ASDMist> Mist;
	float Shaken = 0.f;
	TArray<TWeakObjectPtr<UParticleSystemComponent>> Rehearsed;
	TArray<FString> Tries;
	bool bTriesRead = false;
	int32 TryAt = 0, TryFrame = 0;
};
