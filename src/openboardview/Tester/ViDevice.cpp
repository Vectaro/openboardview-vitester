#include "ViDevice.h"
#include "Lang.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <sstream>

namespace Tester {

static const int kBaud = 921600;
static const float kSimPi = 3.14159265358979f;

static void SleepMs(int ms) {
	std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

ViDevice::ViDevice() {}

ViDevice::~ViDevice() {
	Disconnect();
}

void ViDevice::Connect(const std::string &port) {
	Disconnect();
	stop_  = false;
	state_ = kConnecting;
	{
		std::lock_guard<std::mutex> lk(mtx_);
		portName_ = port;
		status_   = std::string(T("connecting")) + "...";
		jobs_.clear();
		results_.clear();
		failed_.clear();
	}
	thread_ = std::thread(&ViDevice::Run, this, port);
}

void ViDevice::Disconnect() {
	stop_ = true;
	cv_.notify_all();
	if (thread_.joinable()) thread_.join();
	if (state_ != kError) state_ = kDisconnected;
}

std::string ViDevice::Status() {
	std::lock_guard<std::mutex> lk(mtx_);
	return status_;
}

std::string ViDevice::PortName() {
	std::lock_guard<std::mutex> lk(mtx_);
	return portName_;
}

bool ViDevice::IsSim() {
	std::lock_guard<std::mutex> lk(mtx_);
	return portName_ == "SIM";
}

void ViDevice::SetStatus(const std::string &s) {
	std::lock_guard<std::mutex> lk(mtx_);
	status_ = s;
}

void ViDevice::SetRange(int r) {
	range_ = r;
}
void ViDevice::SetAmp(int a) {
	amp_ = a;
}
void ViDevice::SetFreq(int f) {
	freq_ = f;
}

void ViDevice::SetSimLoad(const SimLoad &l) {
	std::lock_guard<std::mutex> lk(mtx_);
	simLoad_ = l;
}

bool ViDevice::GetLive(RawFrame &out, uint64_t lastSeq) {
	std::lock_guard<std::mutex> lk(mtx_);
	if (live_frame_.seq == 0 || live_frame_.seq <= lastSeq) return false;
	out = live_frame_;
	return true;
}

int ViDevice::RequestCapture(int periods, int ampOverride, int rangeOverride) {
	std::lock_guard<std::mutex> lk(mtx_);
	int t = nextTicket_++;
	jobs_.push_back(Job{t, periods, ampOverride, rangeOverride});
	cv_.notify_all();
	return t;
}

bool ViDevice::TakeResult(int ticket, RawFrame &out, bool &failed) {
	std::lock_guard<std::mutex> lk(mtx_);
	failed = false;
	for (auto it = failed_.begin(); it != failed_.end(); ++it) {
		if (*it == ticket) {
			failed_.erase(it);
			failed = true;
			return true;
		}
	}
	for (auto it = results_.begin(); it != results_.end(); ++it) {
		if (it->first == ticket) {
			out = it->second;
			results_.erase(it);
			return true;
		}
	}
	return false;
}

bool ViDevice::Command(const std::string &cmd, std::string &reply) {
	if (sim_) {
		reply = "#OK";
		return true;
	}
	if (!port_.Write(cmd + "\n")) return false;
	auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
	std::string line;
	while (std::chrono::steady_clock::now() < deadline) {
		if (!port_.ReadLine(line, 200)) continue;
		if (!line.empty() && line[0] == '#') {
			reply = line;
			return line.compare(0, 4, "#ERR") != 0;
		}
	}
	return false;
}

bool ViDevice::Apply(int range, int amp, int freq) {
	std::string rep;
	if (range != appliedRange_) {
		if (!Command("R" + std::to_string(range), rep)) return false;
		appliedRange_ = range;
	}
	if (amp != appliedAmp_) {
		if (!Command("A" + std::to_string(amp), rep)) return false;
		appliedAmp_ = amp;
	}
	if (freq != appliedFreq_) {
		if (!Command("F" + std::to_string(freq), rep)) return false;
		appliedFreq_ = freq;
	}
	return true;
}

bool ViDevice::Capture(int periods, RawFrame &out) {
	out.a.clear();
	out.b.clear();
	out.periods = periods;
	if (sim_) {
		SimFrame(periods, out);
		return true;
	}
	if (!port_.Write("C" + std::to_string(periods) + "\n")) return false;
	int f       = appliedFreq_ > 0 ? appliedFreq_ : 100;
	int timeout = (int)((periods + 3) * 1000.0 / f * 1.5) + 1500;
	auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);
	std::string line;
	bool header = false;
	while (std::chrono::steady_clock::now() < deadline) {
		if (!port_.ReadLine(line, 100)) continue;
		if (line.empty() || line[0] == '#') continue;
		if (line[0] == 'F' && line.size() > 1 && line[1] == ' ') {
			int pts = 0, per = 0, ovr = 0;
			float hz = 0;
			if (sscanf(line.c_str(), "F %d %d %d %f", &pts, &per, &ovr, &hz) >= 3) {
				out.overruns = ovr;
				out.freq     = hz > 0 ? hz : (float)f;
				header       = true;
			}
			continue;
		}
		if (line == "E") return header && (int)out.a.size() == kPoints;
		float a, b;
		if (header && sscanf(line.c_str(), "%f %f", &a, &b) == 2) {
			out.a.push_back(a);
			out.b.push_back(b);
		}
	}
	return false;
}

void ViDevice::Run(std::string port) {
	sim_          = (port == "SIM");
	appliedRange_ = appliedAmp_ = appliedFreq_ = -1;
	std::string err, rep;

	if (sim_) {
		SleepMs(200);
		SetStatus(T("simulator"));
	} else {
		std::vector<std::string> candidates;
		if (port == "AUTO")
			candidates = SerialPort::ListPorts();
		else
			candidates.push_back(port);
		if (candidates.empty()) {
			SetStatus(T("no serial ports found: is the tester plugged in?"));
			state_ = kError;
			return;
		}
		bool ok = false;
		for (size_t c = 0; c < candidates.size() && !ok && !stop_; c++) {
			const std::string &p = candidates[c];
			SetStatus(std::string(T("trying")) + " " + p + "...");
			if (!port_.Open(p, kBaud, err)) continue;
			// the ESP32 may reboot when the port opens; give it time
			for (int k = 0; k < 30 && !stop_; k++) SleepMs(50);
			port_.Flush();
			for (int tries = 0; tries < 3 && !ok && !stop_; tries++) {
				ok = Command("?", rep) && rep.size() > 2 && rep[0] == '#';
				if (!ok) SleepMs(300);
			}
			if (ok) {
				std::lock_guard<std::mutex> lk(mtx_);
				portName_ = p;
			} else
				port_.Close();
		}
		if (!ok) {
			SetStatus(port == "AUTO" ? T("no tester answered on any port (firmware flashed? cable?)")
			                         : std::string(T("no answer from")) + " " + port + " " + T("(wrong port, or firmware not flashed?)"));
			state_ = kError;
			return;
		}
		SetStatus(PortName() + "  " + rep.substr(2));
	}
	state_ = kConnected;

	while (!stop_) {
		Job job{0, livePeriods_.load(), -1, -1};
		bool have = false;
		{
			std::unique_lock<std::mutex> lk(mtx_);
			if (!jobs_.empty()) {
				job = jobs_.front();
				jobs_.pop_front();
				have = true;
			} else if (!live_) {
				cv_.wait_for(lk, std::chrono::milliseconds(50));
				continue;
			}
		}
		int range = job.range >= 0 ? job.range : range_.load();
		int amp   = job.amp >= 0 ? job.amp : amp_.load();
		RawFrame fr;
		bool ok = Apply(range, amp, freq_.load()) && Capture(job.periods, fr);
		if (!ok) {
			std::lock_guard<std::mutex> lk(mtx_);
			if (have) failed_.push_back(job.ticket);
			for (auto &j : jobs_) failed_.push_back(j.ticket);
			jobs_.clear();
			status_ = std::string(T("lost connection to")) + " " + portName_;
			state_  = kError;
			port_.Close();
			return;
		}
		fr.range = range;
		fr.amp   = amp;
		std::lock_guard<std::mutex> lk(mtx_);
		fr.seq = ++seq_;
		if (have)
			results_.push_back(std::make_pair(job.ticket, fr));
		else
			live_frame_ = fr;
	}
	port_.Close();
	state_ = kDisconnected;
	SetStatus(T("disconnected"));
}

// ------------------------------------------------------------------ simulator

static float SimLoadCurrent(const SimLoad &L, float v) {
	float i = 0;
	if (L.r > 0) i += v / L.r;
	if (L.diodeGnd && v < -0.6f) i += (v + 0.6f) / 8.0f;
	if (L.diodeRail && v > 0.6f) i += (v - 0.6f) / L.railR;
	return i;
}

void ViDevice::SimFrame(int periods, RawFrame &out) {
	SimLoad L;
	{
		std::lock_guard<std::mutex> lk(mtx_);
		L = simLoad_;
	}
	static const float rsNom[4] = {0, 970.0f, 9910.0f, 100000.0f};
	// a closed relay loads the 3V3 rail that also feeds the scaler references (like on the prototype)
	const float sag   = appliedRange_ > 0 ? 0.97f : 1.0f;
	const float zeroA = 1295.0f * sag, zeroB = 1835.0f * sag, kB = 0.976f;
	int range   = appliedRange_ < 0 ? 0 : appliedRange_;
	int amp     = appliedAmp_ < 0 ? 0 : appliedAmp_;
	float freq  = appliedFreq_ > 0 ? (float)appliedFreq_ : 100.0f;
	float vpk   = amp / 127.0f * 7.4f * 0.92f;
	float rs    = rsNom[range];
	const int S = 16;
	float dt    = 1.0f / (freq * kPoints * S);

	std::vector<double> sa(kPoints, 0), sb(kPoints, 0);
	float vb = 0;
	for (int p = 0; p < periods + 2; p++) {
		for (int k = 0; k < kPoints; k++) {
			for (int s = 1; s <= S; s++) {
				float ph = 2.0f * kSimPi * (k + (float)s / S) / kPoints;
				float va = vpk * std::sin(ph);
				if (range == 0 || L.open) {
					vb = (range == 0) ? va * 0.035f : va; // relays off: only crosstalk reaches B
					continue;
				}
				if (L.shortGnd) {
					vb = 0;
					continue;
				}
				// backward Euler: C (v - vb)/dt + iload(v) - (va - v)/rs = 0, monotonic in v
				float lo = -13, hi = 13;
				for (int it = 0; it < 40; it++) {
					float m = 0.5f * (lo + hi);
					float f = L.c * (m - vb) / dt + SimLoadCurrent(L, m) - (va - m) / rs;
					if (f > 0)
						hi = m;
					else
						lo = m;
				}
				vb = 0.5f * (lo + hi);
			}
			if (p >= 2) {
				float va = vpk * std::sin(2.0f * kSimPi * (k + 1) / kPoints);
				sa[k] += va;
				sb[k] += vb;
			}
		}
	}
	static std::mt19937 rng(12345);
	std::normal_distribution<float> noise(0.0f, 2.0f / std::sqrt((float)periods));
	out.a.resize(kPoints);
	out.b.resize(kPoints);
	for (int k = 0; k < kPoints; k++) {
		float va  = (float)(sa[k] / periods);
		float vbb = (float)(sb[k] / periods);
		out.a[k]  = zeroA - va * 100.0f + noise(rng);
		out.b[k]  = zeroB - vbb * 100.0f / kB + noise(rng);
	}
	out.freq     = freq;
	out.overruns = 0;
	SleepMs((int)((periods + 2) * 1000.0f / freq) + 10);
}

} // namespace Tester
