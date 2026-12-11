#pragma once

// Talks to the ESP32 V-I tester in a background thread so the UI never blocks.
// Protocol (firmware draft 3): R0..R3, A0..A127, F10..F1000, C<n>, ? ; replies "#OK ...", "#ERR ...",
// capture frame "F <points> <periods> <overruns> <hz>", <points> lines "<a_mV> <b_mV>", "E".
// Port name "SIM" runs a built-in simulator instead of real hardware.

#include "SerialPort.h"
#include "ViCurve.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace Tester {

// Load used by the simulator: R to ground, C to ground, diode to ground (conducts below -0.6 V),
// diode to a supply rail (conducts above +0.6 V through railR).
struct SimLoad {
	float r       = 0; // 0 = none
	float c       = 0; // farads, 0 = none
	bool diodeGnd = false;
	bool diodeRail = false;
	float railR   = 150.0f;
	bool open     = true;
	bool shortGnd = false;
};

class ViDevice {
  public:
	enum State { kDisconnected, kConnecting, kConnected, kError };

	ViDevice();
	~ViDevice();

	void Connect(const std::string &port);
	void Disconnect();
	State GetState() const { return state_.load(); }
	std::string Status();
	std::string PortName();
	bool IsSim();

	// Desired settings, applied before the next capture.
	void SetRange(int r);
	void SetAmp(int a);
	void SetFreq(int f);
	int Range() const { return range_.load(); }
	int Amp() const { return amp_.load(); }
	int Freq() const { return freq_.load(); }

	void SetLive(bool on) { live_ = on; }
	void SetLivePeriods(int n) { livePeriods_ = n < 1 ? 1 : (n > 64 ? 64 : n); }
	bool Live() const { return live_.load(); }

	// Latest live frame. Returns true if newer than lastSeq.
	bool GetLive(RawFrame &out, uint64_t lastSeq);

	// One-off capture, optionally with overridden range/amp. Returns a ticket.
	int RequestCapture(int periods, int ampOverride = -1, int rangeOverride = -1);
	// True once the ticket's frame is ready (and removes it). failed=true if it could not be taken.
	bool TakeResult(int ticket, RawFrame &out, bool &failed);

	void SetSimLoad(const SimLoad &l);

  private:
	struct Job {
		int ticket, periods, amp, range;
	};
	void Run(std::string port);
	bool Command(const std::string &cmd, std::string &reply);
	bool Capture(int periods, RawFrame &out);
	bool Apply(int range, int amp, int freq);
	void SimFrame(int periods, RawFrame &out);
	void SetStatus(const std::string &s);

	SerialPort port_;
	std::thread thread_;
	std::atomic<bool> stop_{false};
	std::atomic<State> state_{kDisconnected};
	std::atomic<int> range_{2}, amp_{64}, freq_{100};
	std::atomic<bool> live_{true};
	std::atomic<int> livePeriods_{4};
	int appliedRange_ = -1, appliedAmp_ = -1, appliedFreq_ = -1;
	bool sim_ = false;

	std::mutex mtx_;
	std::condition_variable cv_;
	std::string status_, portName_;
	RawFrame live_frame_;
	uint64_t seq_ = 0;
	std::deque<Job> jobs_;
	std::deque<std::pair<int, RawFrame>> results_;
	std::deque<int> failed_;
	int nextTicket_ = 1;
	SimLoad simLoad_;
};

} // namespace Tester
