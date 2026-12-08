#pragma once

#include "CoreMinimal.h"
#include "SDCoreIncludes.h"
#include "UObject/WeakObjectPtr.h"

// Where each side's controls come from: the fight GameMode gives each side one sd::fight::InputSource and
// asks it for that side's controls every fight frame, without knowing which kind it is (the Strategy
// pattern). The computer (sd::fight::CpuController) is one; these are the others.

// A player: player 0 is the keyboard and the first pad, player 1 the second pad
class FSDPadInput : public sd::fight::InputSource
{
public:
	FSDPadInput(const UObject* InWorldContext, int32 InPlayer) : WorldContext(InWorldContext), Player(InPlayer) {}
	virtual sd::fight::FrameInput nextInput(const sd::fight::Fight& InFight, int Self) override;
	// a pad's button or stick has been used (the HUD's check that a pad works)
	bool HasSeenPad() const { return bPadSeen; }

private:
	TWeakObjectPtr<const UObject> WorldContext;
	int32 Player = 0;
	bool bPadSeen = false;
};

// The training dummy: stands, blocks or blocks crouching (Mode: "stand", "block", "crouch"; the 7, 8 and 9
// keys change it), and plays its own presses at set fight frames (-sddh=60:2/120:D4/150:F~30)
class FSDDummyInput : public sd::fight::InputSource
{
public:
	explicit FSDDummyInput(const FString& InMode) : Mode(InMode) {}
	virtual sd::fight::FrameInput nextInput(const sd::fight::Fight& InFight, int Self) override;
	// the presses for a new fight, from its settings ("sddh=": fight frame, then the input; "F~30" walks
	// forward 30 frames)
	void LoadPresses(const TCHAR* Settings);

private:
	struct FPress
	{
		int32 At = 0;
		int32 Hold = 0;
		sd::fight::FrameInput In;
	};
	const FString& Mode;   // (the GameMode's DummyMode)
	TArray<FPress> Presses;
};

// A scripted run's player (-sdscript=B1,1,1,2,air,1,1,2): plays the script like a player, each input a few
// frames after the attack before it came out. "air" waits for the other fighter to be launched, "wN" waits
// N frames, "HF" / "HB" walk, "J" jumps, "FF" / "BB" dash, "T" throws, "FB" is the fatal blow, "BF2" a
// special ("BF2!" enhanced), and "R:sddistance=110;sdhp2=1" starts a demo reel's next segment: a new fight
// with those settings (TakeSegment)
class FSDScriptInput : public sd::fight::InputSource
{
public:
	explicit FSDScriptInput(const FString& Text);
	virtual sd::fight::FrameInput nextInput(const sd::fight::Fight& InFight, int Self) override;
	// the script has just asked for a new segment: its settings (the command line's names)
	bool TakeSegment(FString& OutSettings);

private:
	TArray<FString> Script;
	int32 ScriptPos = 0;
	int32 ScriptWait = 0;
	bool bScriptWaitSerial = false;
	bool bScriptWaitAir = false;
	uint32 ScriptSerial = 0;
	// the inputs still to send, one per frame (a motion, a jump, a throw)
	TArray<sd::fight::FrameInput> Pending;
	bool bPendingPress = false;
	bool bSegment = false;
	FString Segment;
};
