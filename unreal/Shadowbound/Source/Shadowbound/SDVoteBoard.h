#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDVoteBoard.generated.h"

class UTexture2D;

// One thing to vote for: a tall picture, or a big word on a dark card, its name and a line under it
struct FSDVoteCard
{
	FString Picture;   // data/ui/stages/<Picture>.jpg (empty: Big instead)
	FString Big;
	FString Name;
	FString Note;
};

// Online, once both fighters are chosen: the stages, then the rounds, as tall cards side by side over the whole screen.
// Both players' frames move on them at once, each in its side's colour; a vote that stands fills its tag. When both stand,
// two different ones are drawn for: the light jumps between them, slower and slower, till it stays on one. It only shows;
// ASDSelectGameMode decides.
UCLASS()
class USDVoteBoard : public USDHudPart
{
	GENERATED_BODY()

public:
	void Open(const FString& InTitle, const TArray<FSDVoteCard>& InCards);
	void Close() { Cards.Reset(); }
	bool IsOpen() const { return Cards.Num() > 0; }
	// what a side is on, whether that stands, and who it is
	void SetVote(int32 Of, int32 Card, bool bStands, const FString& Who);
	// both stand: this one it is (ByLot: it had to be drawn for)
	void Decide(int32 Card, bool bByLot, const FString& Whose);
	bool IsDecided() const { return Decided >= 0; }
	// ... and that has been seen
	bool IsSeen() const { return Decided >= 0 && Since > (bLot ? kLotFor : 0.f) + kStaysFor; }
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	static constexpr float kLotFor = 1.7f;     // s the light jumps
	static constexpr float kStaysFor = 1.3f;   // s it stays then
	// the card the light is on (-1: none yet)
	int32 LitNow() const;

	FString Title;
	TArray<FSDVoteCard> Cards;
	TArray<FSlateBrush> Brushes;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Pictures;
	int32 On[2] = {0, 0};
	bool bStanding[2] = {false, false};
	FString Names[2];
	float Glide[2] = {0.f, 0.f};   // where each frame is on its way to
	float Flash[2] = {0.f, 0.f};   // a vote that has just been cast
	int32 Decided = -1;
	bool bLot = false;
	FString Winner;
	float Since = 0.f;
	float Time = 0.f;
};
