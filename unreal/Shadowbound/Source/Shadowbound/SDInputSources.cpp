#include "SDInputSources.h"

#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Parse.h"

using namespace sd::fight;

// ---- a player

FrameInput FSDPadInput::nextInput(const Fight&, int)
{
	FrameInput In;
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext.Get(), Player);
	if (!PC)
	{
		return In;
	}
	auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	const float StickX = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float StickY = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	const bool Right = Down(EKeys::D) || Down(EKeys::Right) || Down(EKeys::Gamepad_DPad_Right) || StickX > 0.5f;
	const bool Left = Down(EKeys::A) || Down(EKeys::Left) || Down(EKeys::Gamepad_DPad_Left) || StickX < -0.5f;
	const bool Up = Down(EKeys::W) || Down(EKeys::Up) || Down(EKeys::Gamepad_DPad_Up) || StickY > 0.5f;
	const bool Dn = Down(EKeys::S) || Down(EKeys::Down) || Down(EKeys::Gamepad_DPad_Down) || StickY < -0.5f;
	In.x = (Right ? 1 : 0) - (Left ? 1 : 0);
	In.y = (Up ? 1 : 0) - (Dn ? 1 : 0);
	uint8 Held = 0;
	if (Down(EKeys::U) || Down(EKeys::Gamepad_FaceButton_Left)) Held |= kButton1;     // □
	if (Down(EKeys::I) || Down(EKeys::Gamepad_FaceButton_Top)) Held |= kButton2;      // △
	if (Down(EKeys::J) || Down(EKeys::Gamepad_FaceButton_Bottom)) Held |= kButton3;   // ✕
	if (Down(EKeys::K) || Down(EKeys::Gamepad_FaceButton_Right)) Held |= kButton4;    // ○
	if (Down(EKeys::L) || Down(EKeys::Gamepad_RightTrigger) || Down(EKeys::Gamepad_RightShoulder)) Held |= kBlock;   // RT 擋
	if (Down(EKeys::O) || Down(EKeys::Gamepad_LeftShoulder)) Held |= kThrow;                                           // LB 摔
	if (Down(EKeys::Gamepad_LeftTrigger)) Held |= kStance;                                                               // LT (+RT: fatal blow)
	if (Down(EKeys::P)) Held |= kStance | kBlock;                                                                        // keyboard fatal blow
	In.held = Held;
	for (const FKey& K : {EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_FaceButton_Bottom,
						  EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right})
	{
		bPadSeen |= Down(K);
	}
	bPadSeen |= FMath::Abs(StickX) > 0.5f || FMath::Abs(StickY) > 0.5f;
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
			What += TEXT("0");
		}
		FrameInput P;   // the dummy faces left: its forward is to the left
		const TCHAR D = What.Len() > 1 ? What[0] : TEXT(' ');
		P.x = D == TEXT('F') ? -1 : D == TEXT('B') ? 1 : 0;
		P.y = D == TEXT('D') ? -1 : D == TEXT('U') ? 1 : 0;
		const TCHAR B = What[What.Len() - 1];
		P.held = B == TEXT('1') ? kButton1 : B == TEXT('2') ? kButton2 : B == TEXT('3') ? kButton3 : B == TEXT('4') ? kButton4 : 0;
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
	// "BF2!": a special enhanced (擋 pressed right after the button)
	const bool bEnhance = Tok.EndsWith(TEXT("!"));
	if (bEnhance)
	{
		Tok.LeftChopInline(1);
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
	if (Tok == TEXT("HF") || Tok == TEXT("HB"))   // walk forward / back for half a second
	{
		FrameInput S;
		S.x = Tok == TEXT("HF") ? 1 : -1;
		for (int32 k = 0; k < 30; ++k)
		{
			Queue(S);
		}
		return nextInput(InFight, Self);
	}
	if (Tok == TEXT("JH"))   // up-forward held a moment: a jump out of a launcher that landed
	{
		FrameInput S;
		S.y = 1;
		S.x = 1;
		for (int32 k = 0; k < 8; ++k)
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
	if (Tok == TEXT("T") || Tok == TEXT("BT") || Tok == TEXT("FB"))
	{
		FrameInput S = Tok == TEXT("BT") ? Stick(TEXT('B')) : FrameInput();
		S.held = Tok == TEXT("FB") ? uint8(kBlock | kStance) : uint8(kThrow);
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
		if (bEnhance)
		{
			FrameInput Bl;
			Bl.held = kBlock;
			Queue(FrameInput());
			Queue(Bl);
			Queue(FrameInput());
		}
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
