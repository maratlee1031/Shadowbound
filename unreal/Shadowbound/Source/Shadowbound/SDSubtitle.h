#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDSubtitle.generated.h"

// What a fighter says, written at the foot of the picture while it is heard: the speaker's name small over the words
// (the look the films' words have). It asks the sounds what is being said; only the winner of a fight speaks.
UCLASS()
class USDSubtitle : public USDHudPart
{
	GENERATED_BODY()

public:
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	FString Who, Words;
	float Showing = 0.f;
};
