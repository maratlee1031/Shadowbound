#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SDCoreIncludes.h"
#include "SDMoveCoach.generated.h"

class APlayerController;
class ASDFightGameMode;
class USDMovePicker;
class USDPadLesson;
struct FSDPadPress;

// Training's move lessons. The player picks one of its character's moves from the list on the left
// (USDMovePicker), and the pad at the foot of the screen (USDPadLesson) plays how to do it, round and
// round, while the player tries it on the dummy. The coach holds the character's lessons
// (sd::fight::MoveGuide), plays the chosen one onto the pad (sd::fight::LessonPlayback), moves the list
// with the right stick, Page Up / Down or the mouse wheel, has the fight kept ready for the move (meter for a
// boost, a dazed dummy for an execution: sd::fight::LessonDrill) and cheers each time the player does it.
// How to Play is the same with no list to choose from: the beginners' course (MoveGuide::course), a step after another
// as each is done, and at its end the way to a first match.
UCLASS(Transient)
class USDMoveCoach : public UObject
{
	GENERATED_BODY()

public:
	void Begin(ASDFightGameMode* InMode, APlayerController* InPlayer);
	void Tick(float DeltaSeconds);
	void End();

private:
	void Choose(int32 Index);
	void CountCourse(float DeltaSeconds, bool bJustDone);
	void NextStep();
	void EndCourse();         // all of it done, or skipped
	// the chosen move on the pad, its notation the way round the player's fighter faces now
	void ShowMove();
	// the list's controls: a step up or down (held: again and again), the right stick's click opens it
	void ReadControls(float DeltaSeconds);
	// a press of the lesson in screen terms for the player's fighter, which faces `Facing`
	static FSDPadPress OnScreen(int32 Dir, uint8 Buttons, int32 Facing);
	// a line on what the move needs, or how to time it ("" none)
	static FString NoteFor(const sd::fight::MoveLesson& Lesson);
	const sd::fight::MoveLesson* Current() const;

	TWeakObjectPtr<ASDFightGameMode> Mode;
	TWeakObjectPtr<APlayerController> Player;
	UPROPERTY(Transient)
	TObjectPtr<USDMovePicker> Picker;
	UPROPERTY(Transient)
	TObjectPtr<USDPadLesson> Pad;

	TUniquePtr<sd::fight::MoveGuide> Guide;
	std::vector<sd::fight::CourseStep> Course;   // (empty: the list)
	float Leave = 0.f;         // seconds a step that is done still stays
	float SkipHeld = 0.f;     // seconds the skip button has been held
	bool bCourseOver = false;
	sd::fight::LessonPlayback Playback;
	int32 Lesson = -1;
	int32 Facing = 1;          // the player's fighter's, when the lesson's notation was last drawn
	float CueFor = 0.f;        // seconds the pad still shows the press of a defence that has its moment
	int32 Done = 0;            // times the player has done the chosen move
	bool bWasDoing = false;    // ... and was doing it last frame
	int32 HeldStep = 0;        // the list's step held down (+1, -1, 0 none) ...
	float HeldFor = 0.f;       // ... for this long
};
