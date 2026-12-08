#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SDWordBoard.generated.h"

class USDAnnouncer;
class UWidgetComponent;
struct FSDAnnouncement;

// where the camera is and where the fighters are, read off the world this frame
struct FSDStageView
{
	FVector Eye = FVector::ZeroVector;
	FRotator View = FRotator::ZeroRotator;
	FVector Forward = FVector::ForwardVector;
	FVector Up = FVector::UpVector;
	float Fov = 90.f;
	TArray<FVector> Bodies;              // the middle of each fighter's body
	FVector Middle = FVector::ZeroVector; // between them

	// false when there is no camera yet
	bool Read(UWorld* World);
};

// The announcer's calls (ROUND, FIGHT, EXECUTION, WINS) stand in the world on a board behind the
// fighters, so the fighters are in front of the words, as in MK. The board faces the camera and, at its
// distance, fills the view exactly, so a call is laid out as it would be on the screen. Actors carrying
// USDFateStage::KeepTag are left alone by the dark stage; the board is one of them.
UCLASS()
class USDWordBoard : public UObject
{
	GENERATED_BODY()

public:
	void Begin(UWorld* InWorld);
	void Say(const FSDAnnouncement& Call);
	// the call on the board gone at once
	void Hush();
	void Tick(float DeltaSeconds);
	void End();
	bool IsOn() const { return Board != nullptr; }
	// a call is still up on the board
	bool IsSaying() const;

private:
	void Place();

	UPROPERTY(Transient)
	TObjectPtr<AActor> Holder;
	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> Board;
	UPROPERTY(Transient)
	TObjectPtr<USDAnnouncer> Words;
	TWeakObjectPtr<UWorld> World;
};
