#include "SDControls.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDSettings.h"

using namespace sd::fight;

namespace
{
	constexpr double kScanEvery = 1.5;      // seconds
	constexpr float kPush = 0.6f;           // a menu's push of the stick ...
	constexpr float kLetGo = 0.3f;          // ... till it is back this near its middle
	constexpr float kSwingBack = 0.3f;      // seconds after a push in which the stick may be swinging back
	constexpr float kMeant = 0.09f;         // ... and how long it has to lean the other way then to be meant

	constexpr float kDead = 0.45f;          // the fight's stick: nothing nearer the middle than this
	constexpr float kUpStraight = 18.f;     // degrees from straight up that are still a jump on the spot
	constexpr float kUpSlant = 66.f;        // ... and up to here a jump forward or back
	constexpr float kDownStraight = 30.f;
	constexpr float kDownSlant = 60.f;

	uint32 BitOf(ESDPadButton B) { return 1u << uint32(B); }
	uint32 BitOf(ESDMenuInput I) { return 1u << uint32(I); }

	// the way the fight's stick points. (The slants up are wide: a jump forward was too easily one on the spot)
	FIntPoint WayOf(const FVector2f& Stick)
	{
		if (Stick.Size() < kDead) return FIntPoint::ZeroValue;
		const int32 X = Stick.X > 0.f ? 1 : -1;
		const float FromUp = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Stick.X), FMath::Abs(Stick.Y)));
		const bool bUp = Stick.Y > 0.f;
		if (FromUp < (bUp ? kUpStraight : kDownStraight)) return FIntPoint(0, bUp ? 1 : -1);
		if (FromUp < (bUp ? kUpSlant : kDownSlant)) return FIntPoint(X, bUp ? 1 : -1);
		return FIntPoint(X, 0);
	}
}

FSDControls& FSDControls::Get()
{
	static FSDControls Instance;
	return Instance;
}

FIntPoint FSDControls::FMenuStick::Step(const FVector2f& Stick, float Seconds)
{
	SinceLast += Seconds;
	const bool bAcross = FMath::Abs(Stick.X) >= FMath::Abs(Stick.Y);
	const float Most = bAcross ? Stick.X : Stick.Y;
	if (Way != FIntPoint::ZeroValue)
	{
		// (also when it goes straight over to the other side)
		if (Stick.X * Way.X + Stick.Y * Way.Y > kLetGo) return FIntPoint::ZeroValue;
		Last = Way;
		Way = FIntPoint::ZeroValue;
		SinceLast = 0.f;
		Leaning = FIntPoint::ZeroValue;
	}
	if (FMath::Abs(Most) < kPush)
	{
		Leaning = FIntPoint::ZeroValue;
		return FIntPoint::ZeroValue;
	}
	const FIntPoint To = bAcross ? FIntPoint(Most > 0.f ? 1 : -1, 0) : FIntPoint(0, Most > 0.f ? 1 : -1);
	Held = To == Leaning ? Held + Seconds : 0.f;
	Leaning = To;
	if (To != Last && SinceLast < kSwingBack && Held < kMeant) return FIntPoint::ZeroValue;
	Way = To;
	return To;
}

int32 FSDControls::OwnerOfPad(int32 Index) const { return bTwoPlayers ? Pads[Index].Side : 0; }

int32 FSDControls::OwnerOfKeys(int32 Set) const
{
	if (!bTwoPlayers) return 0;
	if (Pads.IsEmpty()) return HalfSide[Set] != kNobody ? HalfSide[Set] : Set;
	if (KeysSide != kNobody) return KeysSide;
	return !SideTaken(0) || SideTaken(1) ? 0 : 1;   // (nobody's: it helps out the player without a pad, else the first)
}

void FSDControls::SetTwoPlayers(bool bTwo)
{
	bTwoPlayers = bTwo;
	if (bTwo && !bChosen) FillSides();
}

FString FSDControls::DeviceName(int32 Device) const
{
	if (IsKeys(Device)) return !Pads.IsEmpty() ? TEXT("KEYBOARD") : Device == 0 ? TEXT("KEYBOARD: W A S D") : TEXT("KEYBOARD: ARROWS");
	const bool bPhone = Pad(Device).Via() == FSDPadDevice::EVia::Phone;
	auto NameOf = [bPhone](ESDPadKind Kind)
	{
		if (bPhone) return TEXT("PHONE");
		switch (Kind)
		{
		case ESDPadKind::Xbox: return TEXT("XBOX CONTROLLER");
		case ESDPadKind::PlayStation: return TEXT("PLAYSTATION CONTROLLER");
		case ESDPadKind::Switch: return TEXT("SWITCH CONTROLLER");
		default: return TEXT("CONTROLLER");
		}
	};
	// (numbered when there are more of the kind)
	int32 Number = 1, Same = 0;
	for (int32 i = 0; i < Pads.Num(); ++i)
	{
		if (DeviceKind(i) != DeviceKind(Device) || (Pad(i).Via() == FSDPadDevice::EVia::Phone) != bPhone) continue;
		++Same;
		if (i < Device) ++Number;
	}
	return Same > 1 ? FString::Printf(TEXT("%s %d"), NameOf(DeviceKind(Device)), Number) : FString(NameOf(DeviceKind(Device)));
}

int32& FSDControls::SideRef(int32 Device)
{
	if (!IsKeys(Device)) return Pads[Device].Side;
	return Pads.IsEmpty() ? HalfSide[Device] : KeysSide;
}

int32 FSDControls::SideOf(int32 Device) const { return const_cast<FSDControls*>(this)->SideRef(Device); }

int32 FSDControls::PushOf(int32 Device) const
{
	if (!IsKeys(Device)) return Pads[Device].Push;
	return Pads.IsEmpty() ? KeysPush[Device] : FMath::Clamp(KeysPush[0] + KeysPush[1], -1, 1);
}

bool FSDControls::SideTaken(int32 Side) const
{
	for (int32 d = 0; d < DeviceCount(); ++d)
		if (SideOf(d) == Side) return true;
	return false;
}

void FSDControls::MoveSide(int32 Device, int32 Way)
{
	int32& Mine = SideRef(Device);
	const int32 Place = FMath::Clamp((Mine == 0 ? -1 : Mine == 1 ? 1 : 0) + Way, -1, 1);   // left, the middle, right
	const int32 To = Place < 0 ? 0 : Place > 0 ? 1 : kNobody;
	if (To == Mine) return;
	Mine = kNobody;
	for (int32 d = 0; To != kNobody && d < DeviceCount(); ++d)
	{
		if (SideOf(d) == To) SideRef(d) = SideTaken(1 - To) ? kNobody : 1 - To;
	}
	Mine = To;
	// (in the middle the player still has the side they came from)
	if (SideOf(HomeDevice) != kNobody) Home = SideOf(HomeDevice);
}

void FSDControls::FindHome()
{
	HomeDevice = 0;
	for (int32 d = 0; d < DeviceCount(); ++d)
	{
		if (SideOf(d) == Home)
		{
			HomeDevice = d;
			break;
		}
	}
}

void FSDControls::TakeUpPad(int32 Index)
{
	const int32 Owner = OwnerOfPad(Index);
	if (Owner == kNobody) return;
	Players[Owner].bKeyboard = false;
	Players[Owner].Kind = DeviceKind(Index);
}

void FSDControls::PreferPads()
{
	for (int32 i = Pads.Num() - 1; i >= 0; --i) TakeUpPad(i);
}

void FSDControls::FillSides()
{
	if (!bChosen)
	{
		for (int32 d = 0; d < DeviceCount(); ++d) SideRef(d) = kNobody;
		Home = 0;
	}
	for (int32 Side = 0; Side < 2; ++Side)
		for (int32 d = 0; d < DeviceCount() && !SideTaken(Side); ++d)
			if (SideOf(d) == kNobody) SideRef(d) = Side;
	FindHome();
}

void FSDControls::BeginSides() { FillSides(); }

void FSDControls::KeepSides()
{
	bChosen = true;
	bTwoPlayers = true;
	for (int32 k = 0; k < 2; ++k)
	{
		Players[k].bKeyboard = !HasPad(k);   // (the screens name what each holds now)
		for (int32 i = 0; i < Pads.Num(); ++i)
			if (Pads[i].Side == k) Players[k].Kind = DeviceKind(i);
		UE_LOG(LogTemp, Log, TEXT("[SD] player %d: %s"), k + 1, *Holds(k));
	}
}

bool FSDControls::KeyDown(const FKey& Key) const { return Keyboard.IsValid() && Keyboard->IsInputKeyDown(Key); }
bool FSDControls::KeyJustPressed(const FKey& Key) const { return Keyboard.IsValid() && Keyboard->WasInputKeyJustPressed(Key); }

void FSDControls::Update(const UObject* World, bool bMayScan)
{
	if (Frame == GFrameCounter) return;
	Frame = GFrameCounter;
	const double Now = FPlatformTime::Seconds();
	const float Seconds = float(FMath::Clamp(Now - LastTime, 0.0, 0.1));
	LastTime = Now;
	Keyboard = UGameplayStatics::GetPlayerController(World, 0);
	static const bool bTestPhone = FCString::Strifind(FCommandLine::Get(), TEXT("-sdphone=")) != nullptr;
	const bool bInFront = FPlatformApplicationMisc::IsThisApplicationForeground() || Devices.IsTest() || bTestPhone;
	// (not a run without a window, a test: it is never in front for long)
	static const bool bNoWindow = FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"));
	if (bWasInFront && !bInFront && !bNoWindow) bLost = true;
	bWasInFront = bInFront;
	// (a test may begin in a fight, where no menu has looked for its made-up pads)
	static const bool bTestPads = FCString::Strifind(FCommandLine::Get(), TEXT("-sdpads=")) != nullptr;
	if ((bMayScan || bTestPads) && Now >= NextScan)
	{
		Devices.Scan();
		NextScan = Now + kScanEvery;
	}
	Devices.ScanPhones();
	while (Pads.Num() < Devices.All().Num())
	{
		// a new pad: the side that has none (one that was unplugged and is back), or it waits to be chosen
		const int32 New = Pads.Emplace();
		if (bChosen)
		{
			for (int32 Side = 1; Side >= 0; --Side)
				if (!SideTaken(Side)) Pads[New].Side = Side;
		}
		else FillSides();
		FindHome();
		TakeUpPad(New);
	}
	bAny = false;
	KeyPressed.Reset();
	for (FPlayer& P : Players)
	{
		P.Down = P.Pressed = P.Menu = 0;
		P.Stick = FVector2f::ZeroVector;
		P.bStart = false;
	}
	for (int32 i = 0; i < Pads.Num(); ++i)
	{
		FSDPadDevice& Device = *Devices.All()[i];
		FSDPadState S;
		if (!Device.Read(S))
		{
			UE_LOG(LogTemp, Log, TEXT("[SD] pad gone: %s"), *Device.Name());
			Devices.Remove(i);
			Pads.RemoveAt(i--);
			if (Pads.IsEmpty() && bTwoPlayers)
			{
				HalfSide[0] = KeysSide == 1 ? 1 : 0;   // (the player on the keyboard stays where they were)
				HalfSide[1] = 1 - HalfSide[0];
			}
			FindHome();
			bLost = true;
			continue;
		}
		if (!bInFront) S = FSDPadState();   // (another window has the keys: this one's pads rest too)
		FPad& Pad = Pads[i];
		FPlayer Nobody;
		FPlayer& P = OwnerOfPad(i) == kNobody ? Nobody : Players[OwnerOfPad(i)];
		const uint32 New = S.Buttons & ~Pad.Down;
		Pad.Down = S.Buttons;
		P.Down |= S.Buttons;
		P.Pressed |= New;
		if (S.Stick.Size() > P.Stick.Size()) P.Stick = S.Stick;
		if (New != 0 || S.Stick.Size() > kPush)
		{
			P.bKeyboard = false;
			P.Kind = Device.Kind();
		}
		bAny |= New != 0;
		const FIntPoint Push = Pad.Stick.Step(S.Stick, Seconds);
		auto Say = [&](bool bIt, ESDMenuInput Input) { if (bIt) P.Menu |= BitOf(Input); };
		auto Has = [&](ESDPadButton B) { return (New & BitOf(B)) != 0; };
		Say(Push.Y > 0 || Has(ESDPadButton::Up), ESDMenuInput::Up);
		Say(Push.Y < 0 || Has(ESDPadButton::Down), ESDMenuInput::Down);
		Say(Push.X < 0 || Has(ESDPadButton::Left), ESDMenuInput::Left);
		Say(Push.X > 0 || Has(ESDPadButton::Right), ESDMenuInput::Right);
		// (Nintendo's A, the one that confirms, is on the right)
		const bool bSwitch = Device.Kind() == ESDPadKind::Switch;
		Say(Has(bSwitch ? ESDPadButton::East : ESDPadButton::South), ESDMenuInput::Confirm);
		Say(Has(bSwitch ? ESDPadButton::South : ESDPadButton::East), ESDMenuInput::Back);
		Say(Has(ESDPadButton::LB), ESDMenuInput::PrevTab);
		Say(Has(ESDPadButton::RB), ESDMenuInput::NextTab);
		P.bStart |= Has(ESDPadButton::Menu);
		Pad.Push = Push.X != 0 ? Push.X : int32(Has(ESDPadButton::Right)) - int32(Has(ESDPadButton::Left));
	}
	for (int32 k = 0; k < 2; ++k)
	{
		Players[k].bKeyboard |= !HasPad(k);   // (the screens name its keys)
	}
	ReadMenuKeys();
#if !UE_BUILD_SHIPPING
	if (Devices.IsTest()) PressKeysForTest();
#endif
	// the pads shake as long as they were told to
	for (int32 k = 0; k < 2; ++k)
	{
		FPlayer& P = Players[k];
		P.RumbleLeft = FSDSettings::Get().Rumbles() ? FMath::Max(0.f, P.RumbleLeft - Seconds) : 0.f;
		if (P.RumbleLeft <= 0.f) P.RumbleStrength = 0.f;
		for (int32 i = 0; i < Pads.Num(); ++i)
			if (OwnerOfPad(i) == k) Devices.All()[i]->Rumble(bInFront && !P.bKeyboard ? P.RumbleStrength : 0.f);
	}
	for (int32 i = 0; i < Pads.Num(); ++i) Devices.All()[i]->Tell(OwnerOfPad(i) + 1);
	for (int32 i = 0; i < Pads.Num(); ++i)
		if (OwnerOfPad(i) == kNobody) Devices.All()[i]->Rumble(0.f);
}

#if !UE_BUILD_SHIPPING
void FSDControls::PressKeysForTest()
{
	static TMap<FString, bool> Held;
	FString Text;
	TArray<FString> All, Parts;
	if (!Keyboard.IsValid() || !FParse::Value(FCommandLine::Get(), TEXT("sdpadkeys="), Text, false)) return;
	Text.ParseIntoArray(All, TEXT(","));
	const double Now = FSDPadDevices::TestTime();
	for (const FString& One : All)
	{
		One.ParseIntoArray(Parts, TEXT(":"));
		if (Parts.Num() != 3 || Parts[0] != TEXT("k")) continue;
		const double At = FCString::Atod(*Parts[1]);
		const bool bDown = Now >= At && Now < At + 0.3;
		bool& bWas = Held.FindOrAdd(One);
		if (bDown == bWas) continue;
		bWas = bDown;
		Keyboard->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), FKey(*Parts[2]), bDown ? IE_Pressed : IE_Released, 1.f, false, 0));
	}
}
#endif

void FSDControls::ReadMenuKeys()
{
	KeysPush[0] = KeysPush[1] = 0;
	if (!Keyboard.IsValid()) return;
	struct FMenuKey { FKey Key; ESDMenuInput Input; int32 Set; };
	static const FMenuKey Keys[] = {
		{EKeys::W, ESDMenuInput::Up, 0}, {EKeys::S, ESDMenuInput::Down, 0}, {EKeys::A, ESDMenuInput::Left, 0}, {EKeys::D, ESDMenuInput::Right, 0},
		{EKeys::SpaceBar, ESDMenuInput::Confirm, 0}, {EKeys::J, ESDMenuInput::Confirm, 0}, {EKeys::K, ESDMenuInput::Back, 0},
		{EKeys::Escape, ESDMenuInput::Back, 0}, {EKeys::Q, ESDMenuInput::PrevTab, 0}, {EKeys::E, ESDMenuInput::NextTab, 0},
		{EKeys::Up, ESDMenuInput::Up, 1}, {EKeys::Down, ESDMenuInput::Down, 1}, {EKeys::Left, ESDMenuInput::Left, 1}, {EKeys::Right, ESDMenuInput::Right, 1},
		{EKeys::Enter, ESDMenuInput::Confirm, 1}, {EKeys::NumPadOne, ESDMenuInput::Confirm, 1}, {EKeys::BackSpace, ESDMenuInput::Back, 1},
		{EKeys::NumPadTwo, ESDMenuInput::Back, 1}};
	for (const FMenuKey& K : Keys)
	{
		if (!KeyJustPressed(K.Key)) continue;
		Players[OwnerOfKeys(K.Set)].Menu |= BitOf(K.Input);
		if (K.Input == ESDMenuInput::Left) KeysPush[K.Set] = -1;
		if (K.Input == ESDMenuInput::Right) KeysPush[K.Set] = 1;
	}
	if (KeyJustPressed(EKeys::Escape)) Players[OwnerOfKeys(0)].bStart = true;
	static TArray<FKey> All;
	if (All.Num() == 0)
	{
		EKeys::GetAllKeys(All);
		All.RemoveAll([](const FKey& K) { return K.IsGamepadKey() || K.IsAnalog() || K.IsTouch() || K.IsGesture() || K == EKeys::AnyKey || K.IsMouseButton(); });
	}
	for (const FKey& K : All)
	{
		if (!KeyJustPressed(K)) continue;
		bAny = true;
		if (FSDBindings::CanBind(K)) KeyPressed = K;
		// (whose key it is: the one it does something for)
		for (int32 Set = 0; Set < FSDBindings::kKeySets; ++Set)
			for (int32 a = 0; a < int32(ESDAction::Count); ++a)
				if (FSDBindings::Get().Key(Set, ESDAction(a)) == K) Players[OwnerOfKeys(Set)].bKeyboard = true;
	}
	bAny |= KeyJustPressed(EKeys::LeftMouseButton);
}

FrameInput FSDControls::Fight(int32 Player) const
{
	const FSDBindings& B = FSDBindings::Get();
	const FPlayer& P = Players[Player];
	auto Pad = [&P](ESDPadButton Button) { return (P.Down & BitOf(Button)) != 0; };
	FIntPoint Way = WayOf(P.Stick);
	if (Pad(ESDPadButton::Right) != Pad(ESDPadButton::Left)) Way.X = Pad(ESDPadButton::Right) ? 1 : -1;
	if (Pad(ESDPadButton::Up) != Pad(ESDPadButton::Down)) Way.Y = Pad(ESDPadButton::Up) ? 1 : -1;
	uint8 Held = 0;
	bool bSpare = true;   // the right shoulder guards too, unless it does something of its own
	for (int32 a = 0; a < kSDPadActions; ++a)
	{
		if (Pad(B.Pad(ESDAction(a)))) Held |= FSDBindings::BitOf(ESDAction(a));
		bSpare &= B.Pad(ESDAction(a)) != ESDPadButton::RB;
	}
	if (bSpare && Pad(ESDPadButton::RB)) Held |= kBlock;
	for (int32 Set = 0; Set < FSDBindings::kKeySets; ++Set)
	{
		if (OwnerOfKeys(Set) != Player) continue;
		for (int32 a = 0; a < kSDPadActions; ++a)
			if (KeyDown(B.Key(Set, ESDAction(a)))) Held |= FSDBindings::BitOf(ESDAction(a));
		const int32 X = int32(KeyDown(B.Key(Set, ESDAction::Right))) - int32(KeyDown(B.Key(Set, ESDAction::Left)));
		const int32 Y = int32(KeyDown(B.Key(Set, ESDAction::Up))) - int32(KeyDown(B.Key(Set, ESDAction::Down)));
		if (X != 0) Way.X = X;
		if (Y != 0) Way.Y = Y;
	}
	FrameInput In;
	In.x = Way.X;
	In.y = Way.Y;
	In.held = Held;
#if !UE_BUILD_SHIPPING
	if (Devices.IsTest())
	{
		static FIntVector Last[2];
		const FIntVector Now(Way.X, Way.Y, Held);
		if (Now != Last[Player]) UE_LOG(LogTemp, Log, TEXT("[SD] %.1f s: player %d presses %d %d, buttons %d"), FSDPadDevices::TestTime(), Player + 1, Way.X, Way.Y, int32(Held));
		Last[Player] = Now;
	}
#endif
	return In;
}

bool FSDControls::MenuHeld() const
{
	for (const FPlayer& P : Players)
		if (P.Down & (BitOf(ESDPadButton::South) | BitOf(ESDPadButton::East) | BitOf(ESDPadButton::Menu))) return true;
	for (const FKey& K : {EKeys::Escape, EKeys::Enter, EKeys::SpaceBar, EKeys::J, EKeys::K, EKeys::BackSpace, EKeys::NumPadOne, EKeys::NumPadTwo})
		if (KeyDown(K)) return true;
	return false;
}

TOptional<ESDPadButton> FSDControls::NewButton() const
{
	const uint32 New = Players[0].Pressed | Players[1].Pressed;
	for (int32 b = 0; b < int32(ESDPadButton::Count); ++b)
		if ((New & (1u << b)) != 0 && FSDBindings::CanBind(ESDPadButton(b))) return ESDPadButton(b);
	return {};
}

FString FSDControls::Label(int32 Player, ESDAction Action) const
{
	const FSDBindings& B = FSDBindings::Get();
	if (Players[Player].bKeyboard || Action >= ESDAction::Up)
	{
		const int32 Set = OwnerOfKeys(0) == Player ? 0 : 1;
		return SDPadLook::NameOf(B.Key(Set, Action));
	}
	return SDPadLook::NameOf(B.Pad(Action), Players[Player].Kind);
}

FString FSDControls::Holds(int32 Player) const
{
	for (int32 i = 0; i < Pads.Num(); ++i)
		if (OwnerOfPad(i) == Player) return DeviceName(i);
	for (int32 Set = 0; Set < 2; ++Set)
		if (OwnerOfKeys(Set) == Player) return DeviceName(Pads.Num() + (Pads.IsEmpty() ? Set : 0));
	return TEXT("NO CONTROLLER");
}

bool FSDControls::HasPad(int32 Player) const
{
	for (int32 i = 0; i < Pads.Num(); ++i)
		if (OwnerOfPad(i) == Player) return true;
	return false;
}

bool FSDControls::TakeLost()
{
	const bool bWas = bLost;
	bLost = false;
	return bWas;
}

void FSDControls::Rumble(int32 Player, float Strength, float Seconds)
{
	FPlayer& P = Players[Player];
	if (Strength < P.RumbleStrength && P.RumbleLeft > 0.f) return;
	P.RumbleStrength = Strength;
	P.RumbleLeft = Seconds;
}
