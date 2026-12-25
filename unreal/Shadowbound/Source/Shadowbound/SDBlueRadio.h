#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The game's own Bluetooth: plain C++ and Windows' WinRT, no Unreal in it. Everything slow (searching, connecting, writing)
// happens on a thread of its own; whoever asks gets what is known at this moment and never waits.
//
// Two sorts of controllers:
//   Switch 2's (Joy-Con 2, Pro Controller 2): Windows can't pair them, so they are spoken to from here. One whose SYNC
//     button is held is connected by itself
//   all others (Xbox, PlayStation, Switch, ...): Windows can. The ones waiting to be paired are listed (Nearby); Pair()
//     lets Windows pair one, and from then on it is a pad like one on a cable (FSDPadDevices)
//
// How Switch 2's controllers speak was found out by TheFrano (joycon2cpp) and Misaka10571 (joycon2-connector): MIT licence,
// Copyright (c) 2025 Frano (docs/TEAM.md). This is our own code after theirs.
namespace sd::blue
{
	enum class Model : uint8_t { JoyConLeft, JoyConRight, Pro };

	// a connected Switch 2 controller
	class Link
	{
	public:
		virtual ~Link() = default;
		virtual Model model() const = 0;
		virtual uint64_t address() const = 0;
		// the lowest number no other one of its model had when it came: the nth left and the nth right are a pair
		virtual int slot() const = 0;
		virtual bool connected() const = 0;
		// its last report (empty: none came yet)
		virtual std::vector<uint8_t> report() const = 0;
		// how hard it shakes from now on, 0 .. 1
		virtual void rumble(float strength) = 0;
	};

	// one that Windows could pair
	struct Nearby
	{
		std::string id;     // Windows' own
		std::string name;   // UTF-8
	};

	enum class State : uint8_t { Off, Searching, Connecting, NoBluetooth, Failed };

	class Radio
	{
	public:
		static Radio& get();
		virtual ~Radio() = default;
		virtual void search(bool on) = 0;
		virtual State state() const = 0;
		virtual std::vector<std::shared_ptr<Link>> links() const = 0;
		virtual std::vector<Nearby> nearby() const = 0;
		virtual void pair(const std::string& id) = 0;
		// lets every Switch 2 controller go
		virtual void release() = 0;
	};

	// ---- the bytes (no Bluetooth in these: they can be checked without one)
	struct Reading
	{
		bool up = false, down = false, left = false, right = false;        // the d-pad (a left Joy-Con's four buttons)
		bool south = false, east = false, west = false, north = false;    // by where they are: B, A, Y, X
		bool l = false, zl = false, r = false, zr = false;
		bool minus = false, plus = false;
		bool leftClick = false, rightClick = false;
		float leftX = 0.f, leftY = 0.f, rightX = 0.f, rightY = 0.f;       // -1 .. 1, up is +
	};
	// what a controller's report says (nothing of the half it doesn't have)
	Reading read(Model model, const std::vector<uint8_t>& report);
	std::vector<uint8_t> command(uint8_t id, uint8_t sub, const std::vector<uint8_t>& data);
	std::vector<uint8_t> shake(Model model, float strength, uint8_t turn);
	// which one it is by what it calls out while its SYNC is held (false: not one of them)
	bool tell(uint16_t company, const std::vector<uint8_t>& data, Model& out, bool& known);
}
