#pragma once

#include "CoreMinimal.h"
#include "SDFightInterfaces.h"
#include "SDHudPart.h"
#include "SDTrialSign.generated.h"

// A duel's rule on the screen (sd::fight::Trial), so that the player knows at any moment what is going on and what helps:
// under the rival's bar what it is now ("SHIELD UP"), with a line that runs out when it ends by itself; and in the middle,
// low, what to do about it, with the player's own button drawn as a key.
// Its power on is red; the moment it lies open is white on red, and jumps out as it comes.
UCLASS()
class USDTrialSign : public USDHudPart
{
	GENERATED_BODY()

public:
	void Show(const FSDTrialStatus& InTrial, const FVector2D& InUnderBar) { Next = InTrial; UnderBar = InUnderBar; }
	virtual void Advance(float DeltaSeconds) override;
	// a line that may begin with a button ("[RT]  HOLD BLOCK"), its middle (or its left end) at At; how wide it is
	static float DrawLine(const FSDHudCanvas& Canvas, const FString& Line, const FVector2D& At, int32 Size, const FLinearColor& Color, bool bMiddle = true);

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	FSDTrialStatus Now, Next;
	FVector2D UnderBar = FVector2D::ZeroVector;   // from the top right corner
	float Pop = 0.f;       // what it is has just changed
	float Help = 0.f;      // how much of the middle's words is there
	float Shake = 0.f;     // a blow was wasted on it
	FString Said;          // the words in the middle, as they go
	float Time = 0.f;
};
