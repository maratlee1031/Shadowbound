#include "SDSwitch2Pads.h"

#include "SDBlueRadio.h"

using sd::blue::Link;
using sd::blue::Model;
using sd::blue::Radio;

namespace
{
	constexpr float kRightLean = 0.5f;

	// a hand's part of a pad, or a whole one
	void Fill(const sd::blue::Reading& R, FSDPadState& Out)
	{
		const TPair<bool, ESDPadButton> Map[] = {{R.up, ESDPadButton::Up}, {R.down, ESDPadButton::Down}, {R.left, ESDPadButton::Left},
			{R.right, ESDPadButton::Right}, {R.south, ESDPadButton::South}, {R.east, ESDPadButton::East}, {R.west, ESDPadButton::West},
			{R.north, ESDPadButton::North}, {R.l, ESDPadButton::LB}, {R.r, ESDPadButton::RB}, {R.zl, ESDPadButton::LT}, {R.zr, ESDPadButton::RT},
			{R.minus, ESDPadButton::View}, {R.plus, ESDPadButton::Menu}, {R.leftClick, ESDPadButton::LS}, {R.rightClick, ESDPadButton::RS},
			{R.rightY > kRightLean, ESDPadButton::RightUp}, {R.rightY < -kRightLean, ESDPadButton::RightDown}};
		for (const auto& M : Map) Out.Set(M.Value, M.Key);
		const FVector2f Stick(R.leftX, R.leftY);
		if (Stick.Size() > Out.Stick.Size()) Out.Stick = Stick;
	}

	FString IdOf(const Link& L)
	{
		return L.model() == Model::Pro ? FString::Printf(TEXT("switch2 pro %llu"), L.address()) : FString::Printf(TEXT("switch2 pair %d"), L.slot());
	}

	// what there is now of the pad with this id: a Pro Controller, or both Joy-Cons of a pair. (Empty: not all of it)
	std::vector<std::shared_ptr<Link>> PartsOf(const FString& Id)
	{
		std::vector<std::shared_ptr<Link>> Out;
		bool bLeft = false, bRight = false;
		for (const auto& L : Radio::get().links())
		{
			if (!L->connected() || IdOf(*L) != Id) continue;
			Out.push_back(L);
			bLeft |= L->model() != Model::JoyConRight;
			bRight |= L->model() != Model::JoyConLeft;
		}
		if (!bLeft || !bRight) Out.clear();
		return Out;
	}

	class FSDSwitch2Pad : public FSDPadDevice
	{
	public:
		explicit FSDSwitch2Pad(const FString& InId) : Id(InId), bPro(InId.Contains(TEXT("pro"))) {}
		virtual ~FSDSwitch2Pad() override { Rumble(0.f); }
		virtual ESDPadKind Kind() const override { return ESDPadKind::Switch; }
		virtual EVia Via() const override { return EVia::Bluetooth; }
		virtual bool IsSame(const FString& Other) const override { return Id == Other; }
		virtual FString Name() const override { return bPro ? TEXT("Switch 2 Pro Controller") : TEXT("Joy-Con 2 (L + R)"); }
		virtual bool Read(FSDPadState& Out) override
		{
			const auto All = PartsOf(Id);
			for (const auto& L : All) Fill(sd::blue::read(L->model(), L->report()), Out);
			return !All.empty();
		}
		virtual void Rumble(float Strength) override
		{
			for (const auto& L : PartsOf(Id)) L->rumble(Strength);
		}

	private:
		FString Id;
		bool bPro;
	};
}

FSDSwitch2Pads& FSDSwitch2Pads::Get()
{
	static FSDSwitch2Pads One;
	return One;
}

TArray<FString> FSDSwitch2Pads::Ids() const
{
	TArray<FString> Out;
	for (const auto& L : Radio::get().links())
	{
		const FString Id = IdOf(*L);
		if (L->connected() && !PartsOf(Id).empty()) Out.AddUnique(Id);
	}
	return Out;
}

FSDSwitch2Pads::EHalf FSDSwitch2Pads::Lonely() const
{
	for (const auto& L : Radio::get().links())
		if (L->connected() && L->model() != Model::Pro && PartsOf(IdOf(*L)).empty()) return L->model() == Model::JoyConLeft ? EHalf::Left : EHalf::Right;
	return EHalf::None;
}

TUniquePtr<FSDPadDevice> FSDSwitch2Pads::Make(const FString& Id) const { return MakeUnique<FSDSwitch2Pad>(Id); }

bool FSDSwitch2Pads::SelfTest(FString& OutWrong)
{
	using namespace sd::blue;
	OutWrong.Reset();
	auto Check = [&OutWrong](bool bIt, const TCHAR* What) { if (!bIt) OutWrong += FString(What) + TEXT("; "); };
	auto Report = [](uint8 Right, uint8 Both, uint8 Left)
	{
		std::vector<uint8_t> B(0x3C, 0);
		B[4] = Right;
		B[5] = Both;
		B[6] = Left;
		for (int32 i : {10, 13})   // (both sticks in the middle: 2048, 2048)
		{
			B[i] = 0x00;
			B[i + 1] = 0x08;
			B[i + 2] = 0x80;
		}
		return B;
	};
	Model M = Model::Pro;
	bool bKnown = false;
	Check(tell(0x0553, {1, 0, 3, 0x7E, 5, 0x66, 0x20}, M, bKnown) && bKnown && M == Model::JoyConRight, TEXT("a right one's call"));
	Check(tell(0x0553, {1, 0, 3, 0x7E, 5, 0x67, 0x20}, M, bKnown) && bKnown && M == Model::JoyConLeft, TEXT("a left one's call"));
	Check(tell(0x0553, {1, 0, 3, 0x7E}, M, bKnown) && !bKnown, TEXT("a short call"));
	Check(!tell(0x004C, {1, 0, 3, 0x7E, 5, 0x66, 0x20}, M, bKnown), TEXT("another company's call"));
	const Reading Rest = read(Model::Pro, Report(0, 0, 0));
	Check(Rest.leftX == 0.f && Rest.leftY == 0.f && Rest.rightX == 0.f && !Rest.south && !Rest.up, TEXT("nothing pressed"));
	Check(read(Model::JoyConRight, Report(0x08, 0, 0)).east && !read(Model::JoyConRight, Report(0x08, 0, 0)).south, TEXT("A"));
	Check(read(Model::Pro, Report(0x04, 0, 0)).south, TEXT("B"));
	Check(read(Model::JoyConRight, Report(0x80, 0x02, 0)).zr && read(Model::JoyConRight, Report(0x80, 0x02, 0)).plus, TEXT("ZR and +"));
	Check(read(Model::JoyConLeft, Report(0xFF, 0x01, 0x42)).up && read(Model::JoyConLeft, Report(0xFF, 0x01, 0x42)).l
		&& !read(Model::JoyConLeft, Report(0xFF, 0x01, 0x42)).east, TEXT("a left one's own half only"));
	std::vector<uint8_t> Lean = Report(0, 0, 0);
	Lean[10] = 0xFF;
	Lean[11] = 0x0F;   // its x all the way: 4095, its y in the middle
	const Reading Pushed = read(Model::JoyConLeft, Lean);
	Check(Pushed.leftX == 1.f && Pushed.leftY == 0.f, TEXT("the stick pushed right"));
	std::vector<uint8_t> Up = Report(0, 0, 0);
	Up[11] = Up[14] = 0xF8;
	Up[12] = Up[15] = 0xFF;   // both sticks' y all the way
	const Reading Raised = read(Model::JoyConRight, Up);
	Check(Raised.rightY == 1.f && Raised.rightX == 0.f && Raised.leftY == 0.f, TEXT("the right stick pushed up, and not the left"));
	FSDPadState Pair;   // (a pair: the left one's stick right, the right one's up, its A and X)
	Fill(Pushed, Pair);
	Up[4] = 0x0A;
	Fill(read(Model::JoyConRight, Up), Pair);
	Check(Pair.Stick == FVector2f(1.f, 0.f) && Pair.Has(ESDPadButton::RightUp) && Pair.Has(ESDPadButton::East) && Pair.Has(ESDPadButton::North)
		&& !Pair.Has(ESDPadButton::South) && !Pair.Has(ESDPadButton::West), TEXT("two halves as one pad"));
	Check(command(0x09, 0x07, {1, 0}) == std::vector<uint8_t>({0x09, 0x91, 0x01, 0x07, 0, 2, 0, 0, 1, 0}), TEXT("a command"));
	Check(shake(Model::JoyConLeft, 1.f, 3).size() == 17 && shake(Model::Pro, 1.f, 3).size() == 33 && shake(Model::Pro, 1.f, 3)[1] == 0x53, TEXT("a shake"));
	return OutWrong.IsEmpty();
}
