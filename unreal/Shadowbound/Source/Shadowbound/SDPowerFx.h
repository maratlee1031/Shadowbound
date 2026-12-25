#pragma once

#include "CoreMinimal.h"
#include "SDFightPart.h"
#include "SDPowerFx.generated.h"

class FSDPreload;
class UParticleSystem;
class UParticleSystemComponent;

// How a power (sd::fight::Power) is seen: only on the body that has it, on its hands, and where a blow lands. Thunder
// crackles along the arms once the next blow brings the bolt, and goes into the body with it; leech draws the blood of
// whoever was hit over to the one who hit (ASDBlood); a blink leaves the body's own blur where it was, and a cold light
// where it comes back. The effects are the bought packs' own (Cascade).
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
	// bShown: the fight is what is on the screen (not an execution's film, nor the winner's shot)
	void Advance(float DeltaSeconds, bool bShown);
	// a fighter that has just gone, or come back, by a blink (false: not by one)
	bool NoteHidden(const sd::fight::Fighter& F, int32 Who);
	// before a fight: this fighter's power number N comes up on its body
	void Ignite(int32 Who, int32 N);

private:
	UParticleSystemComponent* Attach(const TCHAR* Path, int32 Who, FName Bone, float Scale, const FVector& Off = FVector::ZeroVector);
	UParticleSystemComponent* Burst(const TCHAR* Path, const FVector& At, const FRotator& Way, float Scale);
	void Crackle(int32 Who, bool bOn);
	const sd::fight::Power* PowerOf(int32 Who, const char* Id) const;
	// testing (-sdfxtry=file): the effects of that list, one after another, on the left fighter
	void Try(float DeltaSeconds);

	struct FSide
	{
		TArray<TWeakObjectPtr<UParticleSystemComponent>> Fists;   // thunder, ready
		float Lit = 0.f;                                          // (before the fight: shown for so long)
		TWeakObjectPtr<UParticleSystemComponent> Shocked;         // thunder went into it ...
		float Shock = 0.f;                                        // ... and shows for so long still
		bool bGone = false;                                       // in a blink ...
		bool bArrives = false;                                    // ... and just back
	};
	FSide Sides[2];
	TArray<TWeakObjectPtr<UParticleSystemComponent>> Rehearsed;
	TArray<FString> Tries;
	bool bTriesRead = false;
	int32 TryAt = 0, TryFrame = 0;
};
