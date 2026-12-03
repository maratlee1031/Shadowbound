#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDAnnouncer.generated.h"

class USoundBase;

// The big words across the middle of the screen: ROUND 1, FIGHT, SEAL THEIR FATE, FATALITY, TIME,
// FRANK WINS. A word is shaded from dark at its top to lit in its middle, comes in a little too big and
// settles, stays, then fades. If a voice clip for it exists in Content/SD/Sounds/Announcer/ (named like
// the word: Round1, Fight, SealTheirFate, Fatality, Time, Wins), it is played as the word appears;
// without the clips the words come silently.
UCLASS()
class USDAnnouncer : public USDHudPart
{
	GENERATED_BODY()

public:
	// shows Word for Seconds; Voice is the clip's name (empty: none)
	void Say(const FString& Word, const FLinearColor& Color, float Seconds, const FString& Voice = FString());
	void Clear() { Left = 0.f; }
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	FString Word;
	FLinearColor Color = FLinearColor::White;
	float Total = 0.f;
	float Left = 0.f;
};
