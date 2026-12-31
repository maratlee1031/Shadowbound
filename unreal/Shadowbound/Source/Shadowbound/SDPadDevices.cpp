#include "SDPadDevices.h"

#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SDPhonePads.h"
#include "SDSwitch2Pads.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <Xinput.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#if PLATFORM_WINDOWS

namespace
{
	using FGetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
	using FSetState = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);

	constexpr float kRightLean = 0.5f;   // how far the right stick leans to count as up or down

	class FSDXboxPad : public FSDPadDevice
	{
	public:
		FSDXboxPad(DWORD InSlot, FGetState InGet, FSetState InSet) : Slot(InSlot), Get(InGet), SetState(InSet) {}
		virtual ~FSDXboxPad() override { Rumble(0.f); }
		virtual ESDPadKind Kind() const override { return ESDPadKind::Xbox; }
		virtual FString Name() const override { return FString::Printf(TEXT("Xbox controller %d"), int32(Slot) + 1); }
		virtual bool IsSame(const FString& Id) const override { return Id == IdOf(Slot); }
		static FString IdOf(DWORD Slot) { return FString::Printf(TEXT("xinput%d"), int32(Slot)); }

		virtual bool Read(FSDPadState& Out) override
		{
			XINPUT_STATE S = {};
			if (Get(Slot, &S) != ERROR_SUCCESS) return false;
			const XINPUT_GAMEPAD& G = S.Gamepad;
			const TPair<WORD, ESDPadButton> Map[] = {
				{XINPUT_GAMEPAD_DPAD_UP, ESDPadButton::Up}, {XINPUT_GAMEPAD_DPAD_DOWN, ESDPadButton::Down},
				{XINPUT_GAMEPAD_DPAD_LEFT, ESDPadButton::Left}, {XINPUT_GAMEPAD_DPAD_RIGHT, ESDPadButton::Right},
				{XINPUT_GAMEPAD_A, ESDPadButton::South}, {XINPUT_GAMEPAD_B, ESDPadButton::East},
				{XINPUT_GAMEPAD_X, ESDPadButton::West}, {XINPUT_GAMEPAD_Y, ESDPadButton::North},
				{XINPUT_GAMEPAD_LEFT_SHOULDER, ESDPadButton::LB}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, ESDPadButton::RB},
				{XINPUT_GAMEPAD_BACK, ESDPadButton::View}, {XINPUT_GAMEPAD_START, ESDPadButton::Menu},
				{XINPUT_GAMEPAD_LEFT_THUMB, ESDPadButton::LS}, {XINPUT_GAMEPAD_RIGHT_THUMB, ESDPadButton::RS}};
			for (const auto& M : Map) Out.Set(M.Value, (G.wButtons & M.Key) != 0);
			Out.Set(ESDPadButton::LT, G.bLeftTrigger > 60);
			Out.Set(ESDPadButton::RT, G.bRightTrigger > 60);
			Out.Stick = FVector2f(FMath::Max(G.sThumbLX / 32767.f, -1.f), FMath::Max(G.sThumbLY / 32767.f, -1.f));
			const float Right = G.sThumbRY / 32767.f;
			Out.Set(ESDPadButton::RightUp, Right > kRightLean);
			Out.Set(ESDPadButton::RightDown, Right < -kRightLean);
			return true;
		}
		virtual void Rumble(float Strength) override
		{
			const WORD Power = WORD(FMath::Clamp(Strength, 0.f, 1.f) * 65535.f);
			if (!SetState || Power == Last) return;
			Last = Power;
			XINPUT_VIBRATION V = {Power, WORD(Power * 0.6f)};
			SetState(Slot, &V);
		}

	private:
		DWORD Slot;
		FGetState Get;
		FSetState SetState;
		WORD Last = 0;
	};

	// a pad read through DirectInput. PlayStation pads, and nearly every other one, number their buttons the same way;
	// a Switch pad has its own order
	class FSDDirectPad : public FSDPadDevice
	{
	public:
		FSDDirectPad(IDirectInputDevice8W* InDevice, const FString& InId, const FString& InName, WORD Vendor, EVia InWay)
			: Device(InDevice), Id(InId), Shown(InName), Way(InWay)
		{
			PadKind = Vendor == 0x054C ? ESDPadKind::PlayStation : Vendor == 0x057E ? ESDPadKind::Switch : ESDPadKind::Other;
		}
		virtual ~FSDDirectPad() override
		{
			Device->Unacquire();
			Device->Release();
		}
		virtual ESDPadKind Kind() const override { return PadKind; }
		virtual FString Name() const override { return Shown; }
		virtual EVia Via() const override { return Way; }
		virtual bool IsSame(const FString& Other) const override { return Id == Other; }

		virtual bool Read(FSDPadState& Out) override
		{
			DIJOYSTATE2 S;
			FMemory::Memzero(S);
			if (FAILED(Device->Poll())) Device->Acquire();
			if (FAILED(Device->GetDeviceState(sizeof(S), &S)))
			{
				Device->Acquire();
				return ++Missed < 60;   // (for a moment after the window comes to the front it can't be read)
			}
			Missed = 0;
			static const ESDPadButton Usual[] = {ESDPadButton::West, ESDPadButton::South, ESDPadButton::East, ESDPadButton::North,
				ESDPadButton::LB, ESDPadButton::RB, ESDPadButton::LT, ESDPadButton::RT, ESDPadButton::View, ESDPadButton::Menu,
				ESDPadButton::LS, ESDPadButton::RS};
			static const ESDPadButton Nintendo[] = {ESDPadButton::South, ESDPadButton::East, ESDPadButton::West, ESDPadButton::North,
				ESDPadButton::LB, ESDPadButton::RB, ESDPadButton::LT, ESDPadButton::RT, ESDPadButton::View, ESDPadButton::Menu,
				ESDPadButton::LS, ESDPadButton::RS};
			const ESDPadButton* Map = PadKind == ESDPadKind::Switch ? Nintendo : Usual;
			for (int32 i = 0; i < UE_ARRAY_COUNT(Usual); ++i) Out.Set(Map[i], (S.rgbButtons[i] & 0x80) != 0);
			if (LOWORD(S.rgdwPOV[0]) != 0xFFFF)
			{
				const DWORD At = S.rgdwPOV[0] / 100;   // degrees, clockwise from up
				Out.Set(ESDPadButton::Up, At >= 293 || At <= 67);
				Out.Set(ESDPadButton::Right, At >= 23 && At <= 157);
				Out.Set(ESDPadButton::Down, At >= 113 && At <= 247);
				Out.Set(ESDPadButton::Left, At >= 203 && At <= 337);
			}
			Out.Stick = FVector2f(S.lX / 1000.f, -S.lY / 1000.f);
			const float Right = (PadKind == ESDPadKind::Switch ? -S.lRy : -S.lRz) / 1000.f;
			Out.Set(ESDPadButton::RightUp, Right > kRightLean);
			Out.Set(ESDPadButton::RightDown, Right < -kRightLean);
			return true;
		}

	private:
		IDirectInputDevice8W* Device;
		FString Id;
		FString Shown;
		EVia Way;
		ESDPadKind PadKind;
		int32 Missed = 0;
	};

	BOOL CALLBACK KeepFound(const DIDEVICEINSTANCEW* Found, void* Into)
	{
		static_cast<TArray<DIDEVICEINSTANCEW>*>(Into)->Add(*Found);
		return DIENUM_CONTINUE;
	}
	BOOL CALLBACK SetRange(const DIDEVICEOBJECTINSTANCEW* Axis, void* Into)
	{
		DIPROPRANGE R;
		R.diph.dwSize = sizeof(R);
		R.diph.dwHeaderSize = sizeof(DIPROPHEADER);
		R.diph.dwHow = DIPH_BYID;
		R.diph.dwObj = Axis->dwType;
		R.lMin = -1000;
		R.lMax = 1000;
		static_cast<IDirectInputDevice8W*>(Into)->SetProperty(DIPROP_RANGE, &R.diph);
		return DIENUM_CONTINUE;
	}
}

struct FSDPadDevices::FLibraries
{
	void* XInput = nullptr;
	FGetState Get = nullptr;
	FSetState SetState = nullptr;
	IDirectInput8W* Direct = nullptr;

	FLibraries()
	{
		XInput = FPlatformProcess::GetDllHandle(TEXT("xinput1_4.dll"));
		if (XInput)
		{
			Get = reinterpret_cast<FGetState>(FPlatformProcess::GetDllExport(XInput, TEXT("XInputGetState")));
			SetState = reinterpret_cast<FSetState>(FPlatformProcess::GetDllExport(XInput, TEXT("XInputSetState")));
		}
		DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&Direct), nullptr);
	}
	~FLibraries()
	{
		if (Direct) Direct->Release();
		if (XInput) FPlatformProcess::FreeDllHandle(XInput);
	}
};

void FSDPadDevices::Scan()
{
	if (ScanTest()) return;
	auto Known = [this](const FString& Id) { return Pads.ContainsByPredicate([&](const TUniquePtr<FSDPadDevice>& P) { return P->IsSame(Id); }); };
	auto Add = [this](TUniquePtr<FSDPadDevice> Pad)
	{
		UE_LOG(LogTemp, Log, TEXT("[SD] pad: %s"), *Pad->Name());
		Pads.Add(MoveTemp(Pad));
	};
	for (DWORD Slot = 0; Libraries->Get && Slot < 4; ++Slot)
	{
		XINPUT_STATE S = {};
		if (!Known(FSDXboxPad::IdOf(Slot)) && Libraries->Get(Slot, &S) == ERROR_SUCCESS)
		{
			Add(MakeUnique<FSDXboxPad>(Slot, Libraries->Get, Libraries->SetState));
		}
	}
	for (const FString& Id : FSDSwitch2Pads::Get().Ids())
	{
		if (!Known(Id)) Add(FSDSwitch2Pads::Get().Make(Id));
	}
	if (!Libraries->Direct) return;
	TArray<DIDEVICEINSTANCEW> Found;
	Libraries->Direct->EnumDevices(DI8DEVCLASS_GAMECTRL, KeepFound, &Found, DIEDFL_ATTACHEDONLY);
	for (const DIDEVICEINSTANCEW& F : Found)
	{
		FGuid Guid;
		FMemory::Memcpy(&Guid, &F.guidInstance, sizeof(Guid));
		const FString Id = Guid.ToString();
		if (Known(Id) || Ignored.Contains(Id)) continue;
		IDirectInputDevice8W* Device = nullptr;
		if (FAILED(Libraries->Direct->CreateDevice(F.guidInstance, &Device, nullptr))) continue;
		// an Xbox pad shows up here as well, with "IG_" in its path: it is read through XInput
		DIPROPGUIDANDPATH Path;
		FMemory::Memzero(Path);
		Path.diph.dwSize = sizeof(Path);
		Path.diph.dwHeaderSize = sizeof(DIPROPHEADER);
		Path.diph.dwHow = DIPH_DEVICE;
		const FString Where = SUCCEEDED(Device->GetProperty(DIPROP_GUIDANDPATH, &Path.diph)) ? FString(Path.wszPath).ToUpper() : FString();
		const bool bXbox = Where.Contains(TEXT("IG_"));
		// (Bluetooth's two ways to a pad, by the services they are named after in its path)
		const bool bBlue = Where.Contains(TEXT("{00001124-")) || Where.Contains(TEXT("{00001812-"));
		if (bXbox || FAILED(Device->SetDataFormat(&c_dfDIJoystick2)))
		{
			Device->Release();
			Ignored.Add(Id);
			continue;
		}
		Device->SetCooperativeLevel(GetActiveWindow(), DISCL_BACKGROUND | DISCL_NONEXCLUSIVE);
		Device->EnumObjects(SetRange, Device, DIDFT_AXIS);
		Device->Acquire();
		Add(MakeUnique<FSDDirectPad>(Device, Id, FString(F.tszProductName), LOWORD(F.guidProduct.Data1),
			bBlue ? FSDPadDevice::EVia::Bluetooth : Where.IsEmpty() ? FSDPadDevice::EVia::Unknown : FSDPadDevice::EVia::Cable));
	}
}

#else

struct FSDPadDevices::FLibraries {};
void FSDPadDevices::Scan() {}

#endif

#if !UE_BUILD_SHIPPING

namespace
{
	// a made-up pad for testing without one: presses what -sdpadkeys= says, "pad:second:button" each, for a third of a
	// second (names as in ESDPadButton, "k:second:key" is the keyboard: FSDControls::PressKeysForTest; "gone": unplugged from then on for 2 s)
	class FSDTestPad : public FSDPadDevice
	{
	public:
		FSDTestPad(int32 InIndex, ESDPadKind InKind) : Index(InIndex), PadKind(InKind) {}
		virtual ESDPadKind Kind() const override { return PadKind; }
		virtual FString Name() const override { return FString::Printf(TEXT("test pad %d"), Index); }
		virtual bool IsSame(const FString& Id) const override { return Id == FString::FromInt(Index); }
		virtual bool Read(FSDPadState& Out) override
		{
			if (Is(TEXT("gone"), 2.0)) return false;
			static const TPair<const TCHAR*, ESDPadButton> Names[] = {{TEXT("up"), ESDPadButton::Up}, {TEXT("down"), ESDPadButton::Down},
				{TEXT("left"), ESDPadButton::Left}, {TEXT("right"), ESDPadButton::Right}, {TEXT("a"), ESDPadButton::South}, {TEXT("b"), ESDPadButton::East},
				{TEXT("x"), ESDPadButton::West}, {TEXT("y"), ESDPadButton::North}, {TEXT("menu"), ESDPadButton::Menu}};
			for (const auto& N : Names) Out.Set(N.Value, Is(N.Key, 0.3));
			return true;
		}
		bool IsGone() const { return Is(TEXT("gone"), 2.0); }

	private:
		bool Is(const TCHAR* What, double For) const
		{
			FString Text;
			FParse::Value(FCommandLine::Get(), TEXT("sdpadkeys="), Text, false);
			TArray<FString> All, Parts;
			Text.ParseIntoArray(All, TEXT(","));
			const double Now = FSDPadDevices::TestTime();
			for (const FString& One : All)
			{
				One.ParseIntoArray(Parts, TEXT(":"));
				if (Parts.Num() == 3 && FCString::Atoi(*Parts[0]) == Index && Parts[2] == What && Now >= FCString::Atod(*Parts[1]) && Now < FCString::Atod(*Parts[1]) + For) return true;
			}
			return false;
		}
		int32 Index;
		ESDPadKind PadKind;
	};
}

double FSDPadDevices::TestTime()
{
	static const double Begun = FPlatformTime::Seconds();
	return FPlatformTime::Seconds() - Begun;
}

bool FSDPadDevices::ScanTest()
{
	FString Text;
	if (!FParse::Value(FCommandLine::Get(), TEXT("sdpads="), Text, false)) return false;
	bTest = true;
	TArray<FString> Kinds;
	Text.ParseIntoArray(Kinds, TEXT(","));
	for (int32 i = 0; i < Kinds.Num(); ++i)
	{
		if (Kinds[i] == TEXT("none") || Pads.ContainsByPredicate([i](const TUniquePtr<FSDPadDevice>& P) { return P->IsSame(FString::FromInt(i)); })) continue;
		TUniquePtr<FSDTestPad> Pad = MakeUnique<FSDTestPad>(i, Kinds[i] == TEXT("playstation") ? ESDPadKind::PlayStation : Kinds[i] == TEXT("switch") ? ESDPadKind::Switch : ESDPadKind::Xbox);
		if (!Pad->IsGone()) Pads.Add(MoveTemp(Pad));
	}
	return true;
}

#else

bool FSDPadDevices::ScanTest() { return false; }

#endif

void FSDPadDevices::ScanPhones()
{
	for (const FString& Id : FSDPhonePads::Get().Ids())
	{
		if (!Pads.ContainsByPredicate([&Id](const TUniquePtr<FSDPadDevice>& P) { return P->IsSame(Id); })) Pads.Add(FSDPhonePads::Get().Make(Id));
	}
}

FSDPadDevices::FSDPadDevices() : Libraries(MakeUnique<FLibraries>())
{
#if !UE_BUILD_SHIPPING
	if (FCString::Strifind(FCommandLine::Get(), TEXT("-sdphone="))) FSDPhonePads::Get().Open();
	if (FParse::Param(FCommandLine::Get(), TEXT("sdswitch2test")))   // (what the Switch 2's controllers say, read right?)
	{
		FString Wrong;
		const bool bRight = FSDSwitch2Pads::SelfTest(Wrong);
		UE_LOG(LogTemp, Log, TEXT("[SD] switch 2 bytes: %s"), bRight ? TEXT("all right") : *Wrong);
	}
#endif
}
FSDPadDevices::~FSDPadDevices()
{
	Pads.Reset();   // (before the libraries they are read through)
}
