#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDAnnouncer.generated.h"

class USoundBase;

// how a call is laid out and how it comes in
enum class ESDAnnounceStyle : uint8
{
	Round,    // a small word over a huge one: ROUND over the number (or FINAL over ROUND)
	Fight,    // comes in fast, then goes off with a flash, a shake and sparks
	Fate,     // EXECUTION: huge and dark red, seeping slowly up out of the black
	Winner,   // the name big, WINS under it, and a note under that (FLAWLESS VICTORY)
	Plain,    // one word (TIME)
	Name,     // a fighter's name across the whole picture in blood red, behind its face before a round
	Plate,    // the match's end (MK1): "<Big> <Small>" (FRANK WINS) small on a dark plate low in the picture,
	          // under the winner's last pose; on at once, and up until the screen cuts away
};

// one call of the announcer
struct FSDAnnouncement
{
	ESDAnnounceStyle Style = ESDAnnounceStyle::Plain;
	FString Big;            // the main word
	FString Small;          // the smaller line (Round: above it; Winner: under it)
	FString Note;           // Winner only: a line under the rest (empty: none)
	float Seconds = 1.5f;
	FString Voice;          // the clip's name (empty: none)
};

// a bit of a call's effects: a spark (in the announcer's pixels)
struct FSDAnnounceBit
{
	FVector2D At = FVector2D::ZeroVector;
	FVector2D Speed = FVector2D::ZeroVector;
	float Age = 0.f;
	float Life = 1.f;
	float Size = 4.f;
	uint8 Kind = 0;         // 0 spark
};

// The big calls across the middle of the screen: ROUND 1, FIGHT, EXECUTION, TIME, FRANK WINS.
// MK style: tall narrow letters (USDHudPart::BigFont) filled with fire; EXECUTION seeps up huge and dark red.
// Each kind has a layout of its own (see ESDAnnounceStyle). Every word fades in as it comes and fades out
// when its time is up. If a voice clip for a call exists in
// Content/SD/Sounds/Announcer/ (Round1, Fight, Execution, Time, Wins), it is played as the call
// appears; without the clips the calls come silently.
// The HUD shows one over the picture; USDFateStage puts another into the world, behind the fighters.
UCLASS()
class USDAnnouncer : public USDHudPart
{
	GENERATED_BODY()

public:
	void Say(const FSDAnnouncement& Call);
	void Clear() { Left = 0.f; Bits.Reset(); }
	// a call is still up (fading out included)
	bool IsSaying() const { return Left > 0.f; }
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	// a thin line out from each side of a gap HalfGap wide round Centre, with a diamond at its inner end
	void DrawRule(const FSDHudCanvas& C, const FVector2D& Centre, float HalfGap, float Reach, float Alpha) const;
	// a word brought in a letter at a time from Start (seconds), Step apart, each dropping into place
	void DrawLetters(const FSDHudCanvas& C, const FString& Line, const FSlateFontInfo& LineFont, const FVector2D& Centre,
		float Shown, float Start, float Step, float Alpha, ESDTextFill Fill, const FLinearColor& Glow) const;

	void Impact(const FVector2D& Centre);
	// how much of a word shows: fading in from Start (seconds into the call), fading out at the call's end
	float Faded(float Start) const;

	FSDAnnouncement Call;
	float Total = 0.f;
	float Left = 0.f;
	float Time = 0.f;
	bool bLanded = false;           // Fight: the impact has gone off
	TArray<FSDAnnounceBit> Bits;
	FRandomStream Random{4321};
	// where the main word was last drawn
	mutable FVector2D WordAt = FVector2D::ZeroVector;
	mutable FVector2D WordSize = FVector2D::ZeroVector;
};
