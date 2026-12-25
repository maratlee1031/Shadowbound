// (no Unreal header in here: Windows' WinRT headers and Unreal's macros don't get along)
#include "SDBlueRadio.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <deque>
#include <map>
#include <mutex>
#include <thread>
#include <utility>

namespace sd::blue
{
	namespace
	{
		constexpr uint16_t kNintendo = 0x0553;                          // the company's number in a Bluetooth advertisement
		constexpr std::array<uint8_t, 4> kCall = {0x01, 0x00, 0x03, 0x7E};   // ... and how a Switch 2 controller's begins
		constexpr size_t kProduct = 5;                                  // where its product number stands after that
		constexpr size_t kWholeReport = 0x10;                           // up to the end of the right stick

		// a stick: 12 bits each way, its middle at 2048
		void stick(const uint8_t* d, float& outX, float& outY)
		{
			constexpr float kRest = 0.08f, kReach = 1.7f;   // it leans no further than this part of its numbers
			const float x = (float(((d[1] & 0x0F) << 8) | d[0]) - 2048.f) / 2048.f;
			const float y = (float((d[2] << 4) | (d[1] >> 4)) - 2048.f) / 2048.f;
			if (std::abs(x) < kRest && std::abs(y) < kRest) return;
			outX = std::clamp(x * kReach, -1.f, 1.f);
			outY = std::clamp(y * kReach, -1.f, 1.f);
		}
	}

	bool tell(uint16_t company, const std::vector<uint8_t>& data, Model& out, bool& known)
	{
		if (company != kNintendo || data.size() < kCall.size() || !std::equal(kCall.begin(), kCall.end(), data.begin())) return false;
		known = false;
		if (data.size() >= kProduct + 2)
		{
			const int product = data[kProduct] | (data[kProduct + 1] << 8);
			known = product == 0x2066 || product == 0x2067 || product == 0x2069;
			out = product == 0x2066 ? Model::JoyConRight : product == 0x2067 ? Model::JoyConLeft : Model::Pro;
		}
		return true;
	}

	Reading read(Model model, const std::vector<uint8_t>& b)
	{
		Reading r;
		if (b.size() < kWholeReport) return r;
		// a Joy-Con's bytes stand where the Pro Controller has the same half of itself: the right half, both, the left half
		const bool hasLeft = model != Model::JoyConRight, hasRight = model != Model::JoyConLeft;
		const uint8_t right = b[4], middle = b[5], left = b[6];
		if (hasRight)
		{
			r.west = right & 0x01;
			r.north = right & 0x02;
			r.south = right & 0x04;
			r.east = right & 0x08;
			r.r = right & 0x40;
			r.zr = right & 0x80;
			r.plus = middle & 0x02;
			r.rightClick = middle & 0x04;
			stick(&b[13], r.rightX, r.rightY);
		}
		if (hasLeft)
		{
			r.down = left & 0x01;
			r.up = left & 0x02;
			r.right = left & 0x04;
			r.left = left & 0x08;
			r.l = left & 0x40;
			r.zl = left & 0x80;
			r.minus = middle & 0x01;
			r.leftClick = middle & 0x08;
			stick(&b[10], r.leftX, r.leftY);
		}
		return r;
	}

	std::vector<uint8_t> command(uint8_t id, uint8_t sub, const std::vector<uint8_t>& data)
	{
		std::vector<uint8_t> all = {id, 0x91, 0x01, sub, 0x00, uint8_t(data.size()), 0x00, 0x00};
		all.insert(all.end(), data.begin(), data.end());
		return all;
	}

	std::vector<uint8_t> shake(Model model, float strength, uint8_t turn)
	{
		constexpr int kHigh = 0x187, kLow = 0x112;   // the motor's two tones
		constexpr float kMost = 450.f;               // of 1023: other drivers go no further, to spare the motor
		const float s = std::clamp(strength, 0.f, 1.f);
		const int high = int(std::lround(0.6f * s * kMost)), low = int(std::lround(s * kMost));
		std::vector<uint8_t> all = {0x00};
		for (int motor = 0; motor < (model == Model::Pro ? 2 : 1); ++motor)
		{
			all.push_back(uint8_t(0x50 | (turn & 0x0F)));
			for (int i = 0; i < 3; ++i)
			{
				all.push_back(uint8_t(kHigh & 0xFF));
				all.push_back(uint8_t((kHigh >> 8) | ((high & 0x3F) << 2)));
				all.push_back(uint8_t((high >> 6) | ((kLow & 0x0F) << 4)));
				all.push_back(uint8_t((kLow >> 4) | ((low & 0x03) << 6)));
				all.push_back(uint8_t(low >> 2));
			}
		}
		return all;
	}
}

#if defined(_WIN32)

#pragma warning(push)
#pragma warning(disable : 4265 4268 4668 4946 5204 5205 5220 5246 5038)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma warning(pop)

namespace sd::blue
{
	namespace
	{
		namespace wf = winrt::Windows::Foundation;
		namespace wb = winrt::Windows::Devices::Bluetooth;
		namespace wa = winrt::Windows::Devices::Bluetooth::Advertisement;
		namespace wg = winrt::Windows::Devices::Bluetooth::GenericAttributeProfile;
		namespace we = winrt::Windows::Devices::Enumeration;
		namespace ws = winrt::Windows::Storage::Streams;
		using Clock = std::chrono::steady_clock;
		using std::chrono::milliseconds;

		constexpr winrt::guid kInput{0xab7de9be, 0x89fe, 0x49ad, {0x82, 0x8f, 0x11, 0x8f, 0x09, 0xdf, 0x7f, 0xd2}};
		constexpr winrt::guid kCommand{0x649d4ac9, 0x8eb7, 0x4e6c, {0xaf, 0x44, 0x1e, 0xa5, 0x4f, 0xe5, 0xf0, 0x05}};
		constexpr winrt::guid kShakeLeft{0x289326cb, 0xa471, 0x485d, {0xa8, 0xf4, 0x24, 0x0c, 0x14, 0xf1, 0x82, 0x41}};
		constexpr winrt::guid kShakeRight{0xfa19b0fb, 0xcd1f, 0x46a7, {0x84, 0xa1, 0xbb, 0xb0, 0x9e, 0x00, 0xc1, 0x49}};
		constexpr winrt::guid kShakePro{0xcc483f51, 0x9258, 0x427d, {0xa9, 0x39, 0x63, 0x0c, 0x31, 0xf7, 0x2b, 0x05}};

		constexpr auto kPatience = std::chrono::seconds(12);     // for one answer while connecting
		constexpr auto kApart = milliseconds(35);                // between two commands
		constexpr auto kShakeEvery = milliseconds(40);
		constexpr auto kForgotten = std::chrono::seconds(6);     // a call not heard again for so long: gone

		ws::IBuffer pack(const std::vector<uint8_t>& bytes)
		{
			ws::DataWriter w;
			w.WriteBytes(winrt::array_view<const uint8_t>(bytes.data(), bytes.data() + bytes.size()));
			return w.DetachBuffer();
		}

		// an answer, but not waited for for ever
		template <class T> T within(wf::IAsyncOperation<T> const& ask)
		{
			if (ask.wait_for(kPatience) != wf::AsyncStatus::Completed)
			{
				ask.Cancel();
				throw winrt::hresult_error(HRESULT_FROM_WIN32(ERROR_TIMEOUT));
			}
			return ask.GetResults();
		}

		class Controller : public Link, public std::enable_shared_from_this<Controller>
		{
		public:
			Controller(uint64_t inAddress, Model inModel, bool inKnown) : at(inAddress), which(inModel), known(inKnown) {}
			Model model() const override { return which; }
			uint64_t address() const override { return at; }
			int slot() const override { return place; }
			bool connected() const override { return alive; }
			std::vector<uint8_t> report() const override
			{
				std::lock_guard<std::mutex> hold(lock);
				return last;
			}
			void rumble(float strength) override { wanted = strength; }

			// (the radio's thread) false: it did not answer as one of them does
			bool connect(int slotOfModel(Model, const void*), const void* radio)
			{
				device = within(wb::BluetoothLEDevice::FromBluetoothAddressAsync(at));
				if (!device) return false;
				try
				{
					quick = device.RequestPreferredConnectionParameters(wb::BluetoothLEPreferredConnectionParameters::ThroughputOptimized());
				}
				catch (winrt::hresult_error const&) {}   // (before Windows 11 there is no asking)
				auto services = within(device.GetGattServicesAsync(wb::BluetoothCacheMode::Uncached));
				if (services.Status() != wg::GattCommunicationStatus::Success) return false;
				wg::GattCharacteristic shakes[3] = {nullptr, nullptr, nullptr};
				for (auto const& service : services.Services())
				{
					auto all = within(service.GetCharacteristicsAsync(wb::BluetoothCacheMode::Uncached));
					if (all.Status() != wg::GattCommunicationStatus::Success) continue;
					for (auto const& c : all.Characteristics())
					{
						const winrt::guid id = c.Uuid();
						if (id == kInput) input = c;
						else if (id == kCommand) commands = c;
						else if (id == kShakeLeft) shakes[int(Model::JoyConLeft)] = c;
						else if (id == kShakeRight) shakes[int(Model::JoyConRight)] = c;
						else if (id == kShakePro) shakes[int(Model::Pro)] = c;
					}
				}
				if (!input || !commands) return false;
				if (!known)   // (it did not say which it is: by the motor it has)
				{
					for (int m = 0; m < 3; ++m)
						if (shakes[m]) which = Model(m);
				}
				motor = shakes[int(which.load())];
				place = slotOfModel(which, radio);
				std::weak_ptr<Controller> weak = weak_from_this();
				reports = input.ValueChanged([weak](auto const&, wg::GattValueChangedEventArgs const& a)
				{
					auto me = weak.lock();
					if (!me) return;
					try
					{
						auto buffer = a.CharacteristicValue();
						auto from = ws::DataReader::FromBuffer(buffer);
						std::vector<uint8_t> bytes(from.UnconsumedBufferLength());
						from.ReadBytes(bytes);
						std::lock_guard<std::mutex> hold(me->lock);
						me->last.swap(bytes);
					}
					catch (...) {}
				});
				gone = device.ConnectionStatusChanged([weak](wb::BluetoothLEDevice const& d, auto const&)
				{
					if (auto me = weak.lock(); me && d.ConnectionStatus() == wb::BluetoothConnectionStatus::Disconnected) me->alive = false;
				});
				const auto told = within(input.WriteClientCharacteristicConfigurationDescriptorAsync(
					wg::GattClientCharacteristicConfigurationDescriptorValue::Notify));
				if (told != wg::GattCommunicationStatus::Success) return false;
				// what it should send, its motor made ready, and its lights: which pair it belongs to
				const std::vector<uint8_t> parts = {0x37, 0, 0, 0};
				std::vector<uint8_t> ready(0x14, 0);
				ready[0] = 0x01;
				if (which == Model::Pro) std::fill(ready.begin() + 1, ready.begin() + 9, uint8_t(0xFF));
				else
				{
					ready[1] = 0x59;
					ready[2] = 0x09;
					std::fill(ready.begin() + 5, ready.begin() + 9, uint8_t(0xFF));
				}
				ready[9] = 0x35;
				ready[11] = 0x46;
				say(0x0C, 0x02, parts);
				say(0x0A, 0x08, ready);
				say(0x0C, 0x04, parts);
				say(0x09, 0x07, {uint8_t(1u << (std::min)(place.load(), 3)), 0, 0, 0, 0, 0, 0, 0});
				alive = device.ConnectionStatus() == wb::BluetoothConnectionStatus::Connected;
				return alive;
			}

			// (the radio's thread) shakes as it was told to
			void work()
			{
				const float now = wanted;
				if (!motor || !alive || (now <= 0.f && still >= 2) || Clock::now() - shaken < kShakeEvery) return;
				if (sending && sending.Status() == wf::AsyncStatus::Started) return;
				shaken = Clock::now();
				still = now > 0.f ? 0 : still + 1;   // (two at rest, in case one is lost)
				sending = motor.WriteValueAsync(pack(shake(which, now, turn++)), wg::GattWriteOption::WriteWithoutResponse);
			}
			bool restless() const { return wanted > 0.f || still < 2; }

			void close()
			{
				alive = false;
				try
				{
					if (input && reports) input.ValueChanged(reports);
					if (device && gone) device.ConnectionStatusChanged(gone);
					if (quick) quick.Close();
					if (device) device.Close();
				}
				catch (...) {}
				input = commands = motor = nullptr;
				device = nullptr;
			}

		private:
			void say(uint8_t id, uint8_t sub, const std::vector<uint8_t>& data)
			{
				within(commands.WriteValueAsync(pack(command(id, sub, data)), wg::GattWriteOption::WriteWithoutResponse));
				std::this_thread::sleep_for(kApart);
			}

			const uint64_t at;
			std::atomic<Model> which;
			const bool known;
			std::atomic<int> place{0};
			std::atomic<bool> alive{false};
			std::atomic<float> wanted{0.f};
			mutable std::mutex lock;
			std::vector<uint8_t> last;
			wb::BluetoothLEDevice device{nullptr};
			wb::BluetoothLEPreferredConnectionParametersRequest quick{nullptr};
			wg::GattCharacteristic input{nullptr}, commands{nullptr}, motor{nullptr};
			winrt::event_token reports{}, gone{};
			wf::IAsyncOperation<wg::GattCommunicationStatus> sending{nullptr};
			Clock::time_point shaken{};
			int still = 2;
			uint8_t turn = 0;
		};

		// does it sound like a game controller? (Windows lists every headset and telephone that waits to be paired)
		bool isPad(std::wstring name)
		{
			std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return wchar_t(std::towlower(c)); });
			for (const wchar_t* word : {L"controller", L"joy-con", L"gamepad", L"dualsense", L"dualshock", L"8bitdo", L"joystick", L"xbox"})
				if (name.find(word) != std::wstring::npos) return true;
			return false;
		}

		class WindowsRadio : public Radio
		{
		public:
			void search(bool on) override
			{
				if (on && !begun.exchange(true)) std::thread([this] { run(); }).detach();   // (it lives as long as the game does)
				{
					std::lock_guard<std::mutex> hold(lock);
					wantSearch = on;
				}
				wake.notify_one();
			}
			State state() const override { return now; }
			std::vector<std::shared_ptr<Link>> links() const override
			{
				std::lock_guard<std::mutex> hold(lock);
				return {all.begin(), all.end()};
			}
			std::vector<Nearby> nearby() const override
			{
				std::lock_guard<std::mutex> hold(lock);
				std::vector<Nearby> out;
				for (const auto& [id, name] : waiting) out.push_back({winrt::to_string(id), winrt::to_string(name)});
				return out;
			}
			void pair(const std::string& id) override
			{
				{
					std::lock_guard<std::mutex> hold(lock);
					toPair.push_back(winrt::to_hstring(id));
				}
				wake.notify_one();
			}
			void release() override
			{
				{
					std::lock_guard<std::mutex> hold(lock);
					letGo = true;
				}
				wake.notify_one();
			}

		private:
			struct Call { uint64_t address; Model model; bool known; };

			void run()
			{
				try
				{
					winrt::init_apartment(winrt::apartment_type::multi_threaded);
				}
				catch (...)
				{
					now = State::Failed;
					return;
				}
				for (;;)
				{
					bool on, drop;
					std::deque<Call> found;
					std::deque<winrt::hstring> pairs;
					{
						std::unique_lock<std::mutex> hold(lock);
						bool shaking = false;
						for (const auto& c : all) shaking |= c->restless();
						wake.wait_for(hold, shaking ? milliseconds(8) : all.empty() ? milliseconds(250) : milliseconds(16));
						on = wantSearch;
						drop = std::exchange(letGo, false);
						found.swap(calls);
						pairs.swap(toPair);
					}
					try
					{
						if (on != searching || (on && now == State::NoBluetooth && Clock::now() > again)) on ? listen() : hush();
						for (const auto& id : pairs) pairNow(id);
						if (on) for (const Call& c : found) take(c);
						std::vector<std::shared_ptr<Controller>> mine;
						{
							std::lock_guard<std::mutex> hold(lock);
							mine = all;
						}
						for (const auto& c : mine)
						{
							if (drop || !c->connected())
							{
								c->close();
								std::lock_guard<std::mutex> hold(lock);
								all.erase(std::remove(all.begin(), all.end(), c), all.end());
								continue;
							}
							try { c->work(); }
							catch (winrt::hresult_error const&) {}
						}
					}
					catch (...)
					{
						now = State::Failed;
					}
				}
			}

			void listen()
			{
				hush();
				searching = true;
				again = Clock::now() + std::chrono::seconds(3);
				auto adapter = within(wb::BluetoothAdapter::GetDefaultAsync());
				if (!adapter || !adapter.IsLowEnergySupported())
				{
					now = State::NoBluetooth;
					return;
				}
				watcher = wa::BluetoothLEAdvertisementWatcher();
				watcher.ScanningMode(wa::BluetoothLEScanningMode::Active);
				watcher.Received([this](auto const&, wa::BluetoothLEAdvertisementReceivedEventArgs const& a)
				{
					try
					{
						for (auto const& m : a.Advertisement().ManufacturerData())
						{
							auto from = ws::DataReader::FromBuffer(m.Data());
							std::vector<uint8_t> bytes(from.UnconsumedBufferLength());
							from.ReadBytes(bytes);
							Model model = Model::Pro;
							bool known = false;
							if (!tell(m.CompanyId(), bytes, model, known)) continue;
							const uint64_t at = a.BluetoothAddress();
							{
								std::lock_guard<std::mutex> hold(lock);
								if (std::any_of(calls.begin(), calls.end(), [at](const Call& c) { return c.address == at; })) return;
								calls.push_back({at, model, known});
							}
							wake.notify_one();
						}
					}
					catch (...) {}
				});
				watcher.Stopped([this](auto const&, wa::BluetoothLEAdvertisementWatcherStoppedEventArgs const& a)
				{
					if (a.Error() != wb::BluetoothError::Success) now = State::NoBluetooth;   // (Bluetooth switched off meanwhile)
				});
				try
				{
					watcher.Start();
				}
				catch (winrt::hresult_error const&)   // (there, but switched off)
				{
					now = State::NoBluetooth;
					watcher = nullptr;
					return;
				}
				now = State::Searching;
				// and those Windows can pair: the classic ones and the low energy ones
				for (auto const& what : {wb::BluetoothDevice::GetDeviceSelectorFromPairingState(false), wb::BluetoothLEDevice::GetDeviceSelectorFromPairingState(false)})
				{
					auto w = we::DeviceInformation::CreateWatcher(what, nullptr, we::DeviceInformationKind::AssociationEndpoint);
					w.Added([this](auto const&, we::DeviceInformation const& d)
					{
						if (!isPad(std::wstring(d.Name()))) return;
						std::lock_guard<std::mutex> hold(lock);
						waiting[d.Id()] = d.Name();
					});
					w.Updated([](auto const&, auto const&) {});
					w.Removed([this](auto const&, we::DeviceInformationUpdate const& d)
					{
						std::lock_guard<std::mutex> hold(lock);
						waiting.erase(d.Id());
					});
					w.Start();
					others.push_back(w);
				}
			}

			void hush()
			{
				searching = false;
				if (watcher)
				{
					try { watcher.Stop(); } catch (...) {}
					watcher = nullptr;
				}
				for (auto& w : others)
				{
					try { w.Stop(); } catch (...) {}
				}
				others.clear();
				std::lock_guard<std::mutex> hold(lock);
				waiting.clear();
				calls.clear();
				now = State::Off;
			}

			void take(const Call& c)
			{
				{
					std::lock_guard<std::mutex> hold(lock);
					if (std::any_of(all.begin(), all.end(), [&](const auto& k) { return k->address() == c.address; })) return;
				}
				if (auto until = resting.find(c.address); until != resting.end() && Clock::now() < until->second) return;
				now = State::Connecting;
				auto one = std::make_shared<Controller>(c.address, c.model, c.known);
				bool worked = false;
				try
				{
					worked = one->connect(&WindowsRadio::freeSlot, this);
				}
				catch (winrt::hresult_error const&) {}
				if (worked)
				{
					std::lock_guard<std::mutex> hold(lock);
					all.push_back(one);
				}
				else
				{
					one->close();
					resting[c.address] = Clock::now() + std::chrono::seconds(2);
				}
				now = searching ? State::Searching : State::Off;
			}

			static int freeSlot(Model model, const void* radio)
			{
				const WindowsRadio& me = *static_cast<const WindowsRadio*>(radio);
				std::lock_guard<std::mutex> hold(me.lock);
				for (int slot = 0;; ++slot)
					if (std::none_of(me.all.begin(), me.all.end(), [&](const auto& c) { return c->model() == model && c->slot() == slot; })) return slot;
			}

			void pairNow(winrt::hstring const& id)
			{
				now = State::Connecting;
				try
				{
					auto device = within(we::DeviceInformation::CreateFromIdAsync(id, nullptr, we::DeviceInformationKind::AssociationEndpoint));
					auto custom = device.Pairing().Custom();
					auto yes = custom.PairingRequested(winrt::auto_revoke, [](auto const&, we::DevicePairingRequestedEventArgs const& a)
					{
						if (a.PairingKind() == we::DevicePairingKinds::ConfirmOnly) a.Accept();   // (the player chose it on the page)
					});
					within(custom.PairAsync(we::DevicePairingKinds::ConfirmOnly));
				}
				catch (winrt::hresult_error const&) {}
				now = searching ? State::Searching : State::Off;
			}

			mutable std::mutex lock;
			std::condition_variable wake;
			std::atomic<bool> begun{false};
			std::atomic<State> now{State::Off};
			// (kept under the lock)
			bool wantSearch = false, letGo = false;
			std::deque<Call> calls;
			std::deque<winrt::hstring> toPair;
			std::map<winrt::hstring, winrt::hstring> waiting;
			std::vector<std::shared_ptr<Controller>> all;
			// (the thread's own)
			bool searching = false;
			Clock::time_point again{};
			std::map<uint64_t, Clock::time_point> resting;
			wa::BluetoothLEAdvertisementWatcher watcher{nullptr};
			std::vector<we::DeviceWatcher> others;
		};
	}

	Radio& Radio::get()
	{
		static WindowsRadio* radio = new WindowsRadio;   // (never taken away: its thread may still be at work as the game ends)
		return *radio;
	}
}

#else

namespace sd::blue
{
	namespace
	{
		class NoRadio : public Radio
		{
		public:
			void search(bool) override {}
			State state() const override { return State::NoBluetooth; }
			std::vector<std::shared_ptr<Link>> links() const override { return {}; }
			std::vector<Nearby> nearby() const override { return {}; }
			void pair(const std::string&) override {}
			void release() override {}
		};
	}
	Radio& Radio::get()
	{
		static NoRadio radio;
		return radio;
	}
}

#endif
