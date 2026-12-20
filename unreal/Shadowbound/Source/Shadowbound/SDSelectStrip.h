#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDSelectStrip.generated.h"

// A choice on the select screen once both fighters are chosen: a dark band across the bottom of the screen
// with its title, the things to choose from side by side and the buttons. As it is, the one chosen sits in the
// middle and the strip slides to it as the choice moves, the others dim and fading out towards the screen's
// edges (a subclass draws each: DrawItem); a subclass can also lay them out its own way (DrawChoices).
// Part of USDSelectWidget; it only shows, ASDSelectGameMode decides.
UCLASS(Abstract)
class USDSelectStrip : public USDHudPart
{
	GENERATED_BODY()

public:
	// -1: nothing (the strip is put away)
	void ShowChoice(int32 Index);
	virtual void Advance(float DeltaSeconds) override;

protected:
	// one thing to choose, round `Centre`. Near: 1 in the middle .. 0 a place away from it; Alpha: fading out at the edges
	virtual void DrawItem(const FSDHudCanvas& Canvas, int32 Index, const FVector2D& Centre, float Near, float Alpha) const {}
	virtual int32 Count() const { return 0; }
	virtual FString Title() const { return FString(); }
	// what the confirm button does ("FIGHT")
	virtual FString Confirms() const { return TEXT("FIGHT"); }

	// how tall the band is (in the screen's units, 1920 x 1080 at 1080p)
	virtual float BandHeight() const { return 400.f; }
	virtual void DrawChoices(const FSDHudCanvas& Canvas) const;

	virtual void Draw(const FSDHudCanvas& Canvas) const override;
	// where the strip is on its way to the one chosen (1.5: halfway from the second to the third)
	float At() const { return Scroll; }
	// a slow breath of light for the chosen one's frame (0.7 .. 1)
	float Pulse() const;

	static const FLinearColor White;
	static const FLinearColor Grey;
	static const FLinearColor Red;

private:
	int32 Chosen = -1;
	float Scroll = 0.f;   // the one in the middle (slides to Chosen)
	float Time = 0.f;
};
