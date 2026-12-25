#pragma once

#include "CoreMinimal.h"
#include "SDHudPart.h"
#include "SDPadDevices.h"
#include "SDPadLesson.generated.h"

class UTexture2D;

// One press on the pad as the lesson shows it: the left stick in screen terms (-1, 0, +1 each way: right
// and up are +1) and the buttons (the fight's Button bits: 1 2 3 4 are X Y A B, block RT, throw LB,
// stance LT)
struct FSDPadPress
{
	int32 StickX = 0;
	int32 StickY = 0;
	uint8 Buttons = 0;
	bool IsEmpty() const { return StickX == 0 && StickY == 0 && Buttons == 0; }
};

// The move lessons' picture of the pad, at the foot of the screen: the pad (data/ui/pad.png) with its
// buttons lighting up and its left stick moving as the move is played on it, and above it the move's
// name and how it is written, the part being pressed now lit. When the player does the move, a cheer.
// The part paints itself over the whole screen and keeps to the bottom middle.
UCLASS()
class USDPadLesson : public USDHudPart
{
	GENERATED_BODY()

public:
	// the move taught: its name, how it is written (a press at a time) and a line on what it needs ("" none).
	// (Again for the same move when the fighter turns round: the notation is in screen terms.)
	void SetMove(const FString& InTitle, const TArray<FSDPadPress>& InNotation, const FString& InNote);
	// the controls as the lesson plays them now, and the part of the notation they are doing (-1: none)
	void ShowPress(const FSDPadPress& Press, int32 Part);
	// How to Play: how far the button that skips it all is held (0 .. 1)
	void SetSkipping(float InSkipping) { Skipping = InSkipping; }
	// How to Play: which step this is, what it is for, and how often it has been done of how often it has to be
	void SetCourse(int32 Step, int32 Steps, const FString& Why, int32 InTimesDone, int32 InTimes);
	// ... all of them done: well done, and what next
	void EndCourse();
	// the player has just done the move, Count times since it was chosen
	void Cheer(int32 Count);
	virtual void Advance(float DeltaSeconds) override;

protected:
	virtual void NativeConstruct() override;
	virtual void Draw(const FSDHudCanvas& Canvas) const override;

private:
	// the pad and what is lit on it; Left / Top: its top left, Scale: screen pixels a pixel of the picture
	void DrawPad(const FSDHudCanvas& Canvas, float Left, float Top, float Scale) const;
	// ... or, for a player without one, the keys
	void DrawKeys(const FSDHudCanvas& Canvas, float CentreX, float Foot) const;
	// the name and the notation in a row centred on CentreX
	void DrawRow(const FSDHudCanvas& Canvas, float CentreX, float Y) const;
	void DrawCourse(const FSDHudCanvas& Canvas) const;
	// ... how to skip a step (a tap) or all of it (held), the button drawn as it is on the pad
	void DrawSkips(const FSDHudCanvas& Canvas, const FVector2D& Middle) const;
	// one part of the notation from At (its left, centred up and down); returns how wide it is. With
	// bDraw false it only measures.
	float DrawPress(const FSDHudCanvas& Canvas, const FSDPadPress& Press, const FVector2D& At, float Alpha, bool bDraw) const;

	void ShowPadOf(ESDPadKind Kind);

	ESDPadKind Kind = ESDPadKind::Xbox;
	bool bKeys = false;   // the player is on the keyboard: the presses are written as keys
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PadPicture;
	FSlateBrush PadBrush;

	FString Title;
	FString Note;
	TArray<FSDPadPress> Notation;
	FSDPadPress Now;
	int32 Part = -1;
	float Skipping = 0.f;
	int32 Done = 0;
	int32 CourseStep = 0;   // (0: no course)
	int32 CourseSteps = 0;
	FString CourseWhy;
	int32 TimesDone = 0;
	int32 Times = 1;
	bool bCourseOver = false;
	float CheerLeft = 0.f;            // seconds the cheer still shows
	FVector2D Knob = FVector2D::ZeroVector;   // the stick's knob as drawn, easing to where the stick is
};
