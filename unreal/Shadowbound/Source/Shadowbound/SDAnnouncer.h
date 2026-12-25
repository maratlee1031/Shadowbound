#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDAnnouncer.generated.h"

class FSDPreload;
class USoundBase;

// how a call is laid out and how it comes in
enum class ESDAnnounceStyle : uint8
{
	Round,    // a small word over a huge one: ROUND over the number (or FINAL over ROUND)
	Fight,    // comes in fast, then goes off with a flash, a shake and sparks
	Fate,     // EXECUTION: comes down on the picture, huge and blood red, and hangs there bleeding, a heart beating in it
	Winner,   // the name big, WINS under it, and a note under that (FLAWLESS VICTORY), beside the winner's picture (Small: the
	          // side it stands on, LEFT or RIGHT)
	Plain,    // one word (TIME)
	Name,     // a fighter's name as the match opens on it: small, low in the picture, on its own side (Small: LEFT, RIGHT)
};

// one call of the announcer
struct FSDAnnouncement
{
	ESDAnnounceStyle Style = ESDAnnounceStyle::Plain;
	FString Big;            // the main word
	FString Small;          // the smaller line (Round: above it; Winner: under it)
	FString Note;           // Winner: a line under the rest (empty: none). Round: anything, when it is said over the stage and not on black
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
// In tall letters of their own (FSDLettering), golden; EXECUTION is slammed on, huge and bleeding.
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
	// its voices, to be had ready before the first call
	static void WantAll(FSDPreload& Preload);
	// the beat EXECUTION throbs with (the dark stage's lights do as well), so many seconds in: 1 on a thump, 0 between
	static float Heartbeat(float Seconds);
	void Clear() { Left = 0.f; Bits.Reset(); }
	// a call is still up (fading out included)
	bool IsSaying() const { return Left > 0.f; }
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	// a fighter's name, `Shown` seconds in
	void DrawName(const FSDHudCanvas& Canvas, float Shown) const;
	// the match's end on its dark plate, `Shown` seconds in
	// the call in the announcer's own letters (FSDLettering); false: one of them is not in the set
	bool DrawLettered(const FSDHudCanvas& Canvas, const FVector2D& Middle) const;
	// a thin line out from each side of a gap HalfGap wide round Centre, with a diamond at its inner end
	void DrawRule(const FSDHudCanvas& C, const FVector2D& Centre, float HalfGap, float Reach, float Alpha) const;
	void Impact(const FVector2D& Centre);
	// EXECUTION's blood, `After` seconds after it landed, round a word so big: thrown out, and running down from it
	void DrawGore(const FSDHudCanvas& C, const FVector2D& Centre, const FVector2D& Word, float After, float Alpha) const;
	// how much of a word shows: fading in from Start (seconds into the call), fading out at the call's end
	float Faded(float Start) const;

	FSDAnnouncement Call;
	float Total = 0.f;
	float Left = 0.f;
	float Time = 0.f;
	bool bLanded = false;           // Fight: the impact has gone off
	int32 Beats = -1;               // Fate: which of its heartbeats was heard last
	TArray<FSDAnnounceBit> Bits;
	FRandomStream Random{4321};
	// where the main word was last drawn
	mutable FVector2D WordAt = FVector2D::ZeroVector;
	mutable FVector2D WordSize = FVector2D::ZeroVector;
};
