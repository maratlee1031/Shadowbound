#include "SDBindings.h"

#include "Misc/ConfigCacheIni.h"
#include "SDCoreIncludes.h"

namespace
{
	const TCHAR* kSection = TEXT("Shadowbound.Controls");
	const TCHAR* kKeySetNames[] = {TEXT("Keys1"), TEXT("Keys2")};

	const ESDPadButton kPadDefaults[kSDPadActions] = {ESDPadButton::West, ESDPadButton::North, ESDPadButton::South, ESDPadButton::East,
		ESDPadButton::RT, ESDPadButton::LB, ESDPadButton::RS};
	const FKey& KeyDefault(int32 Set, int32 Action)
	{
		static const FKey Defaults[][int32(ESDAction::Count)] = {
			{EKeys::U, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::O, EKeys::Y, EKeys::W, EKeys::S, EKeys::A, EKeys::D},
			{EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadSix, EKeys::NumPadZero,
				EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right}};
		return Defaults[Set][Action];
	}
	const TCHAR* kActionNames[] = {TEXT("Front punch"), TEXT("Back punch"), TEXT("Front kick"), TEXT("Back kick"), TEXT("Block"),
		TEXT("Throw"), TEXT("Boost"), TEXT("Jump"), TEXT("Crouch"), TEXT("Walk left"), TEXT("Walk right")};
}

FSDBindings& FSDBindings::Get()
{
	static FSDBindings Instance;
	return Instance;
}

FSDBindings::FSDBindings()
{
	for (int32 a = 0; a < kSDPadActions; ++a) PadButtons[a] = kPadDefaults[a];
	for (int32 s = 0; s < kKeySets; ++s)
		for (int32 a = 0; a < int32(ESDAction::Count); ++a) Keys[s][a] = KeyDefault(s, a);
	Load();
}

const TCHAR* FSDBindings::NameOf(ESDAction Action) { return kActionNames[int32(Action)]; }

uint8 FSDBindings::BitOf(ESDAction Action)
{
	using namespace sd::fight;
	static const uint8 Bits[] = {kButton1, kButton2, kButton3, kButton4, kBlock, kThrow, kSuper};
	return int32(Action) < kSDPadActions ? Bits[int32(Action)] : 0;
}

void FSDBindings::SetPad(ESDAction Action, ESDPadButton Button)
{
	const int32 Mine = int32(Action);
	for (int32 a = 0; a < kSDPadActions; ++a)
		if (a != Mine && PadButtons[a] == Button) PadButtons[a] = PadButtons[Mine];
	PadButtons[Mine] = Button;
	Save();
}

void FSDBindings::SetKey(int32 Set, ESDAction Action, const FKey& Key)
{
	const FKey Old = Keys[Set][int32(Action)];
	for (int32 s = 0; s < kKeySets; ++s)
		for (int32 a = 0; a < int32(ESDAction::Count); ++a)
			if (Keys[s][a] == Key) Keys[s][a] = Old;
	Keys[Set][int32(Action)] = Key;
	Save();
}

void FSDBindings::ResetPad()
{
	for (int32 a = 0; a < kSDPadActions; ++a) PadButtons[a] = kPadDefaults[a];
	Save();
}

void FSDBindings::ResetKeys(int32 Set)
{
	// (through SetKey: a key the other player has taken meanwhile is swapped back)
	for (int32 a = 0; a < int32(ESDAction::Count); ++a) SetKey(Set, ESDAction(a), KeyDefault(Set, a));
}

bool FSDBindings::CanBind(ESDPadButton Button)
{
	return Button >= ESDPadButton::South && Button <= ESDPadButton::RS && Button != ESDPadButton::View && Button != ESDPadButton::Menu;
}

bool FSDBindings::CanBind(const FKey& Key)
{
	return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsMouseButton() && !Key.IsAnalog() && !Key.IsTouch() && !Key.IsGesture()
		&& Key != EKeys::AnyKey && Key != EKeys::Escape && Key != EKeys::F11
		&& Key != EKeys::F12;
}

void FSDBindings::Load()
{
	if (!GConfig) return;
	TArray<FString> Parts;
	FString Text;
	if (GConfig->GetString(kSection, TEXT("Pad"), Text, GGameUserSettingsIni))
	{
		Text.ParseIntoArray(Parts, TEXT(","));
		for (int32 a = 0; a < kSDPadActions && Parts.Num() == kSDPadActions; ++a)
			if (const int32 B = FCString::Atoi(*Parts[a]); B >= 0 && B < int32(ESDPadButton::Count) && CanBind(ESDPadButton(B))) PadButtons[a] = ESDPadButton(B);
	}
	for (int32 s = 0; s < kKeySets; ++s)
	{
		if (!GConfig->GetString(kSection, kKeySetNames[s], Text, GGameUserSettingsIni)) continue;
		Text.ParseIntoArray(Parts, TEXT(","));
		for (int32 a = 0; a < int32(ESDAction::Count) && Parts.Num() == int32(ESDAction::Count); ++a)
			if (const FKey K{FName(*Parts[a])}; CanBind(K)) Keys[s][a] = K;
	}
}

void FSDBindings::Save() const
{
	if (!GConfig) return;
	TArray<FString> Parts;
	for (const ESDPadButton B : PadButtons) Parts.Add(FString::FromInt(int32(B)));
	GConfig->SetString(kSection, TEXT("Pad"), *FString::Join(Parts, TEXT(",")), GGameUserSettingsIni);
	for (int32 s = 0; s < kKeySets; ++s)
	{
		Parts.Reset();
		for (const FKey& K : Keys[s]) Parts.Add(K.ToString());
		GConfig->SetString(kSection, kKeySetNames[s], *FString::Join(Parts, TEXT(",")), GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}

bool SDPadLook::IsFace(ESDPadButton Button) { return Button >= ESDPadButton::South && Button <= ESDPadButton::North; }

FString SDPadLook::NameOf(ESDPadButton Button, ESDPadKind Kind)
{
	// South, East, West, North, LB, RB, LT, RT, View, Menu, LS, RS
	static const TCHAR* const Names[][12] = {
		{TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y"), TEXT("LB"), TEXT("RB"), TEXT("LT"), TEXT("RT"), TEXT("View"), TEXT("Menu"), TEXT("L3"), TEXT("R3")},
		{TEXT("\x00D7"), TEXT("\x25CB"), TEXT("\x25A1"), TEXT("\x25B3"), TEXT("L1"), TEXT("R1"), TEXT("L2"), TEXT("R2"), TEXT("Share"), TEXT("Options"), TEXT("L3"), TEXT("R3")},
		{TEXT("B"), TEXT("A"), TEXT("Y"), TEXT("X"), TEXT("L"), TEXT("R"), TEXT("ZL"), TEXT("ZR"), TEXT("-"), TEXT("+"), TEXT("LS"), TEXT("RS")},
		{TEXT("2"), TEXT("3"), TEXT("1"), TEXT("4"), TEXT("L1"), TEXT("R1"), TEXT("L2"), TEXT("R2"), TEXT("Select"), TEXT("Start"), TEXT("L3"), TEXT("R3")}};
	static const TCHAR* const Pad[] = {TEXT("Up"), TEXT("Down"), TEXT("Left"), TEXT("Right")};
	if (Button < ESDPadButton::South) return Pad[int32(Button)];
	const int32 i = int32(Button) - int32(ESDPadButton::South);
	return i < 12 ? Names[int32(Kind)][i] : TEXT("R");
}

FLinearColor SDPadLook::ColourOf(ESDPadButton Button, ESDPadKind Kind)
{
	const int32 i = int32(Button) - int32(ESDPadButton::South);
	static const FLinearColor Xbox[] = {FLinearColor(0.37f, 0.67f, 0.31f), FLinearColor(0.78f, 0.24f, 0.22f), FLinearColor(0.24f, 0.47f, 0.78f), FLinearColor(0.84f, 0.69f, 0.24f)};
	static const FLinearColor Sony[] = {FLinearColor(0.45f, 0.6f, 0.9f), FLinearColor(0.9f, 0.35f, 0.35f), FLinearColor(0.85f, 0.5f, 0.75f), FLinearColor(0.3f, 0.75f, 0.62f)};
	if (IsFace(Button) && Kind == ESDPadKind::Xbox) return Xbox[i];
	if (IsFace(Button) && Kind == ESDPadKind::PlayStation) return Sony[i];
	return FLinearColor(0.85f, 0.85f, 0.87f);
}

FString SDPadLook::NameOf(const FKey& Key)
{
	static const TMap<FKey, const TCHAR*> Short = {
		{EKeys::NumPadZero, TEXT("Num 0")}, {EKeys::NumPadOne, TEXT("Num 1")}, {EKeys::NumPadTwo, TEXT("Num 2")}, {EKeys::NumPadThree, TEXT("Num 3")},
		{EKeys::NumPadFour, TEXT("Num 4")}, {EKeys::NumPadFive, TEXT("Num 5")}, {EKeys::NumPadSix, TEXT("Num 6")}, {EKeys::NumPadSeven, TEXT("Num 7")},
		{EKeys::NumPadEight, TEXT("Num 8")}, {EKeys::NumPadNine, TEXT("Num 9")}, {EKeys::SpaceBar, TEXT("Space")},
		{EKeys::LeftShift, TEXT("L Shift")}, {EKeys::RightShift, TEXT("R Shift")}, {EKeys::LeftControl, TEXT("L Ctrl")}, {EKeys::RightControl, TEXT("R Ctrl")},
		{EKeys::LeftAlt, TEXT("L Alt")}, {EKeys::RightAlt, TEXT("R Alt")}};
	if (const TCHAR* const* Name = Short.Find(Key)) return *Name;
	return Key.GetDisplayName(false).ToString();
}
