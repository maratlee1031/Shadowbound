#include "SDInputSources.h"

#include "Misc/Parse.h"
#include "SDControls.h"

using namespace sd::fight;

// ---- a player

FrameInput FSDPadInput::nextInput(const Fight&, int)
{
	const FrameInput In = FSDControls::Get().Fight(Player);
	bPadSeen |= FSDControls::Get().HasPad(Player);
	return In;
}

// ---- the training dummy

FrameInput FSDDummyInput::nextInput(const Fight& InFight, int)
{
	FrameInput In;
	const int32 Now = InFight.frame();
	for (const FPress& P : Presses)
	{
		if (P.Hold > 0 ? (Now >= P.At && Now < P.At + P.Hold) : (Now == P.At || Now == P.At - 1))   // the direction a frame early, then the button
		{
			In = P.In;
			if (Now == P.At - 1) In.held = 0;
			return In;
		}
	}
	if (Mode == TEXT("block"))
	{
		In.held = kBlock;
	}
	else if (Mode == TEXT("crouch"))
	{
		In.y = -1;
		In.held = kBlock;
	}
	return In;
}

void FSDDummyInput::LoadPresses(const TCHAR* Settings)
{
	Presses.Reset();
	FString Text;
	if (!FParse::Value(Settings, TEXT("sddh="), Text))
	{
		return;
	}
	TArray<FString> Items;
	Text.ParseIntoArray(Items, TEXT("/"));
	for (const FString& Item : Items)
	{
		FString At, What, Hold;
		if (!Item.Split(TEXT(":"), &At, &What) || What.IsEmpty()) continue;
		FPress DP;
		DP.At = FCString::Atoi(*At);
		if (What.Split(TEXT("~"), &What, &Hold))   // a direction held a while (a walk)
		{
			DP.Hold = FCString::Atoi(*Hold);
			if (What.Len() == 1 && FString(TEXT("FBDU")).Contains(What)) What += TEXT("0");   // (no button)
		}
		FrameInput P;   // the dummy faces left: its forward is to the left
		const TCHAR D = What.Len() > 1 ? What[0] : TEXT(' ');
		P.x = D == TEXT('F') ? -1 : D == TEXT('B') ? 1 : 0;
		P.y = D == TEXT('D') ? -1 : D == TEXT('U') ? 1 : 0;
		const TCHAR B = What[What.Len() - 1];
		P.held = B == TEXT('1') ? kButton1 : B == TEXT('2') ? kButton2 : B == TEXT('3') ? kButton3 : B == TEXT('4') ? kButton4
			: B == TEXT('K') ? kBlock : B == TEXT('T') ? kThrow : 0;
		DP.In = P;
		Presses.Add(DP);
	}
}

// ---- a script

FSDScriptInput::FSDScriptInput(const FString& Text)
{
	Text.ParseIntoArray(Script, TEXT(","));
}

bool FSDScriptInput::TakeSegment(FString& OutSettings)
{
	if (!bSegment)
	{
		return false;
	}
	bSegment = false;
	OutSettings = Segment;
	return true;
}

FrameInput FSDScriptInput::nextInput(const Fight& InFight, int Self)
{
	FrameInput In;
	const Fighter& Me = InFight.fighter(Self);
	if (Pending.Num() > 0)
	{
		In = Pending[0];
		Pending.RemoveAt(0);
		if (Pending.Num() == 0 && bPendingPress)
		{
			bPendingPress = false;
			ScriptSerial = Me.anim().serial;
			bScriptWaitSerial = true;
			ScriptWait = 0;
		}
		return In;
	}
	if (bScriptWaitAir)
	{
		if (!InFight.fighter(1 - Self).airborne()) return In;
		bScriptWaitAir = false;
		ScriptWait = 6;
	}
	if (bScriptWaitSerial)
	{
		if (Me.anim().serial == ScriptSerial && ScriptWait-- > -60) return In;
		bScriptWaitSerial = false;
		ScriptWait = 6;
	}
	if (ScriptWait > 0)
	{
		--ScriptWait;
		return In;
	}
	if (ScriptPos >= Script.Num()) return In;
	FString Tok = Script[ScriptPos++].TrimStartAndEnd();
	if (Tok == TEXT("R") || Tok.StartsWith(TEXT("R:")))   // the next segment of a demo reel: a new fight
	{
		Segment = Tok.Len() > 2 ? Tok.Mid(2).Replace(TEXT(";"), TEXT(" ")) : FString(TEXT(" "));
		bSegment = true;
		Pending.Reset();
		bPendingPress = bScriptWaitSerial = bScriptWaitAir = false;
		ScriptWait = 0;
		return FrameInput();
	}
	if (Tok == TEXT("air"))
	{
		bScriptWaitAir = true;
		return In;
	}
	if (Tok.StartsWith(TEXT("w")))
	{
		ScriptWait = FCString::Atoi(*Tok.Mid(1));
		return In;
	}
	auto Stick = [](TCHAR D)
	{
		FrameInput S;
		S.x = D == TEXT('F') ? 1 : D == TEXT('B') ? -1 : 0;
		S.y = D == TEXT('D') ? -1 : D == TEXT('U') ? 1 : 0;
		return S;
	};
	auto Queue = [&](const FrameInput& F) { Pending.Add(F); };
	if (Tok == TEXT("HF") || Tok == TEXT("HB") || Tok == TEXT("HD") || Tok == TEXT("HK") || Tok == TEXT("HDK"))
	{
		// half a second of walking forward or back, crouching, blocking, blocking low
		FrameInput S;
		S.x = Tok == TEXT("HF") ? 1 : Tok == TEXT("HB") ? -1 : 0;
		S.y = Tok.StartsWith(TEXT("HD")) ? -1 : 0;
		S.held = Tok.EndsWith(TEXT("K")) ? uint8(kBlock) : uint8(0);
		for (int32 k = 0; k < 30; ++k)
		{
			Queue(S);
		}
		return nextInput(InFight, Self);
	}
	if (Tok == TEXT("J") || Tok == TEXT("JU") || Tok == TEXT("JB"))
	{
		FrameInput S;
		S.y = 1;
		S.x = Tok == TEXT("J") ? 1 : Tok == TEXT("JB") ? -1 : 0;
		Queue(S);
		return nextInput(InFight, Self);
	}
	if (Tok == TEXT("FF") || Tok == TEXT("BB"))
	{
		Queue(Stick(Tok[0]));
		Queue(FrameInput());
		Queue(Stick(Tok[0]));
		ScriptWait = 6;
		return nextInput(InFight, Self);
	}
	if (Tok == TEXT("T") || Tok == TEXT("BT") || Tok == TEXT("BO"))
	{
		FrameInput S = Tok == TEXT("BT") ? Stick(TEXT('B')) : FrameInput();
		S.held = Tok == TEXT("BO") ? uint8(kSuper) : uint8(kThrow);   // BO: a boost
		Queue(S);
		Queue(FrameInput());
		ScriptWait = 10;
		return nextInput(InFight, Self);
	}
	if (Tok.Len() >= 3 && FChar::IsDigit(Tok[Tok.Len() - 1]))   // a special: a motion, then the button
	{
		for (int32 k = 0; k < Tok.Len() - 2; ++k)
		{
			Queue(Stick(Tok[k]));
		}
		FrameInput Last = Stick(Tok[Tok.Len() - 2]);
		const TCHAR B = Tok[Tok.Len() - 1];
		Last.held = B == TEXT('1') ? kButton1 : B == TEXT('2') ? kButton2 : B == TEXT('3') ? kButton3 : kButton4;
		Queue(Last);
		Queue(FrameInput());
		bPendingPress = true;
		return nextInput(InFight, Self);
	}
	const TCHAR Dir = Tok.Len() > 1 ? Tok[0] : TEXT(' ');
	const TCHAR Btn = Tok[Tok.Len() - 1];
	In.x = Dir == TEXT('F') ? 1 : Dir == TEXT('B') ? -1 : 0;
	In.y = Dir == TEXT('D') ? -1 : Dir == TEXT('U') ? 1 : 0;
	In.held = Btn == TEXT('1') ? kButton1 : Btn == TEXT('2') ? kButton2 : Btn == TEXT('3') ? kButton3 : kButton4;
	ScriptSerial = Me.anim().serial;
	bScriptWaitSerial = true;
	ScriptWait = 0;
	return In;
}
