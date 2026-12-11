#include "NetAnalysis.h"
#include "Lang.h"

#include "../BRDBoard.h"

#include <algorithm>
#include <cctype>
#include <functional>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <set>

namespace Tester {

static std::string Upper(std::string s) {
	for (auto &ch : s) ch = (char)toupper((unsigned char)ch);
	return s;
}

std::string RefPrefix(const std::string &refdes) {
	std::string p;
	for (char ch : refdes) {
		if (isalpha((unsigned char)ch))
			p += (char)toupper((unsigned char)ch);
		else
			break;
	}
	return p;
}

PartKind KindOf(const Component &c) {
	switch (c.component_type) {
		case Component::kComponentTypeDummy: return kPartTestPoint;
		case Component::kComponentTypeResistor: return kPartRes;
		case Component::kComponentTypeCapacitor: return kPartCap;
		case Component::kComponentTypeIC:
		case Component::kComponentTypeDiode:
		case Component::kComponentTypeTransistor: return kPartSemi;
		case Component::kComponentTypeConnector: return kPartConn;
		default: break;
	}
	std::string p = RefPrefix(c.name);
	// laptop power-section parts carry an extra 'P' (PR, PC, PL, PQ, PU, PD, PJ)
	if (p.size() >= 2 && p[0] == 'P' && p != "PP" && p != "PAD" && p != "PF" && p != "PS") p = p.substr(1);
	static const char *res[]  = {"R", "RN", "RA", "RP", "VR", "NTC", "TH", "RT", nullptr};
	static const char *cap[]  = {"C", "CE", "EC", "TC", "CA", nullptr};
	static const char *link[] = {"L", "FB", "FL", "XW", "F", "PF", "BEAD", "JP", "SJ", "NT", nullptr};
	static const char *semi[] = {"U", "IC", "Q", "D", "LED", "ZD", "DZ", "TR", "Z", "CR", "VD", "DB", nullptr};
	static const char *conn[] = {"J", "CN", "CON", "P", "JK", "CONN", "SK", "USB", "HDMI", nullptr};
	static const char *tp[]   = {"TP", "PP", "PAD", "TPAD", nullptr};
	auto in = [&](const char **list) {
		for (int k = 0; list[k]; k++)
			if (p == list[k]) return true;
		return false;
	};
	if (in(res)) return kPartRes;
	if (in(cap)) return kPartCap;
	if (in(link)) return kPartLink;
	if (in(semi)) return kPartSemi;
	if (in(conn)) return kPartConn;
	if (in(tp)) return kPartTestPoint;
	std::string mfg = c.mfgcode;
	for (auto &ch : mfg) ch = (char)toupper((unsigned char)ch);
	if (mfg.find("TEST") != std::string::npos || (c.pins.size() == 1 && p != "J" && p != "CN")) return kPartTestPoint;
	if (p.empty()) return kPartUnknown;
	// two-letter schemes like CF12 / RE44 / UI3 (type letter + sheet letter)
	switch (p[0]) {
		case 'R': return kPartRes;
		case 'C': return kPartCap;
		case 'L':
		case 'F': return kPartLink;
		case 'U':
		case 'Q':
		case 'D': return kPartSemi;
		case 'J': return kPartConn;
		default: return kPartOther;
	}
}

float PartValue(const Component &c, PartKind kind) {
	if (kind != kPartRes && kind != kPartCap) return -1;
	const std::string &m = c.mfgcode;
	size_t i = 0;
	while (i < m.size() && isspace((unsigned char)m[i])) i++;
	// number, optionally with the multiplier letter in place of the decimal point (4K7, 2U2, 4R7)
	std::string num;
	char mult = 0;
	for (; i < m.size(); i++) {
		char ch = m[i];
		if (isdigit((unsigned char)ch) || ch == '.')
			num += ch;
		else if (!mult && !num.empty() && isalpha((unsigned char)ch)) {
			mult = (char)toupper((unsigned char)ch);
			if (i + 1 < m.size() && isdigit((unsigned char)m[i + 1]) && num.find('.') == std::string::npos) {
				num += '.';
				continue;
			}
			i++;
			break;
		} else
			break;
	}
	if (num.empty() || num == ".") return -1;
	if (!mult && i < m.size() && isalnum((unsigned char)m[i])) return -1;
	double v = atof(num.c_str());
	if (kind == kPartCap) {
		switch (mult) {
			case 'P': return (float)(v * 1e-12);
			case 'N': return (float)(v * 1e-9);
			case 'U': return (float)(v * 1e-6);
			case 'F': return (float)v; // "1F" supercap
			default: return -1;
		}
	}
	switch (mult) {
		case 0:
		case 'R':
		case 'E': return (float)v;
		case 'K': return (float)(v * 1e3);
		case 'M': return (float)(v * 1e6);
		default: return -1;
	}
}

const char *KindName(PartKind k) {
	switch (k) {
		case kPartRes: return T("resistor");
		case kPartCap: return T("capacitor");
		case kPartLink: return T("inductor/ferrite/fuse");
		case kPartSemi: return T("IC/transistor/diode");
		case kPartConn: return T("connector");
		case kPartTestPoint: return T("test point");
		case kPartOther: return T("other");
		default: return T("unknown");
	}
}

bool LooksLikeGround(const std::string &netName) {
	std::string n = Upper(netName);
	if (n == "GND" || n == "GROUND" || n == "VSS" || n == "AGND" || n == "DGND" || n == "PGND" || n == "SGND" || n == "GND_EARTH")
		return true;
	if (n.compare(0, 4, "GND_") == 0 || n.compare(0, 4, "GND-") == 0) return true;
	if (n.size() > 4 && n.compare(n.size() - 4, 4, "_GND") == 0) return true;
	return false;
}

bool LooksLikeRail(const std::string &netName) {
	std::string n = Upper(netName);
	if (n.empty()) return false;
	if (n[0] == '+') return true;
	if (n.compare(0, 2, "PP") == 0 && n.size() > 2 && (isdigit((unsigned char)n[2]) || n[2] == 'V' || n[2] == 'B')) return true;
	static const char *keys[] = {"VCC", "VDD", "VIN", "VBAT", "VCORE", "VBUS", "VREG", "VSYS", "VAUX", "VMEM", "PWR", "VGFX", "VCCIO", nullptr};
	for (int k = 0; keys[k]; k++)
		if (n.find(keys[k]) != std::string::npos) return true;
	// 3V3, 1V8, 5V, 12V, 1.05V ...
	for (size_t k = 0; k + 1 < n.size(); k++) {
		if (isdigit((unsigned char)n[k]) && n[k + 1] == 'V') {
			bool startOk = (k == 0) || !isalpha((unsigned char)n[k - 1]) || n[k - 1] == 'P' || n[k - 1] == 'V' || n[k - 1] == '_';
			if (startOk) return true;
		}
	}
	return false;
}

static std::string NameKey(const std::string &name) {
	std::string out;
	bool digits = false, inRun = false;
	for (char ch : name) {
		if (isdigit((unsigned char)ch)) {
			digits = true;
			if (!inRun) out += '#';
			inRun = true;
		} else {
			out += (char)toupper((unsigned char)ch);
			inRun = false;
		}
	}
	return digits ? out : std::string();
}

// DQS_P / DQS_N, PCIE_TX5_P / _N, USB_D+ / D-: both halves of a pair are alike
static std::string PairKey(const std::string &name) {
	std::string u = Upper(name);
	size_t n      = u.size();
	if (n < 3) return "";
	std::string base;
	if ((u.compare(n - 2, 2, "_P") == 0 || u.compare(n - 2, 2, "_N") == 0) && n > 3)
		base = u.substr(0, n - 2) + "_~";
	else if (u[n - 1] == '+' || u[n - 1] == '-')
		base = u.substr(0, n - 1) + "~";
	else if ((u[n - 1] == 'P' || u[n - 1] == 'N') && isdigit((unsigned char)u[n - 2]))
		base = u.substr(0, n - 1) + "~";
	else {
		// _P_ / _N_ inside (CLK_PCIE_P_SSD)
		size_t p = u.find("_P_");
		if (p == std::string::npos) p = u.find("_N_");
		if (p == std::string::npos) return "";
		base = u.substr(0, p) + "_~_" + u.substr(p + 3);
	}
	std::string k = NameKey(base);
	return k.empty() ? base : k;
}

// ------------------------------------------------------------------ areas

const char *AreaName(int area) {
	switch (area) {
		case kAreaCpu: return T("CPU / chipset");
		case kAreaRam: return T("RAM");
		case kAreaGpu: return T("Graphics chip");
		case kAreaVram: return T("Video memory");
		case kAreaPower: return T("Power supplies");
		case kAreaCharger: return T("Charging / battery");
		case kAreaUsb: return T("USB / Type-C");
		case kAreaDisplay: return T("Display / camera");
		case kAreaAudio: return T("Audio");
		case kAreaStorage: return T("Storage");
		case kAreaNetwork: return T("Network (LAN, Wi-Fi)");
		case kAreaEc: return T("EC, BIOS, keyboard, fan");
		case kAreaOther: return T("Unrecognised nets");
		default: return "?";
	}
}

const char *AreaHint(int area) {
	switch (area) {
		case kAreaCpu: return T("Processor, PCH/chipset, its clocks, resets, RTC and power-management signals");
		case kAreaRam: return T("DDR data/address lines, memory supplies (VDDQ, VTT), SO-DIMM slots");
		case kAreaGpu: return T("Discrete GPU signals, PCIe to the GPU, GPU core supply");
		case kAreaVram: return T("GDDR lines and the video-memory supply (FBVDDQ)");
		case kAreaPower: return T("Supply rails and the parts of the regulators: no power, no turn-on, shorts");
		case kAreaCharger: return T("Adapter input, charger, battery connector: does not charge, no power from the adapter");
		case kAreaUsb: return T("USB ports, Type-C, Thunderbolt, VBUS");
		case kAreaDisplay: return T("eDP/LVDS, HDMI, backlight, panel power, camera");
		case kAreaAudio: return T("HD Audio codec, speakers, microphone, headphone jack");
		case kAreaStorage: return T("SATA, M.2/NVMe, card reader");
		case kAreaNetwork: return T("Ethernet, Wi-Fi/Bluetooth module");
		case kAreaEc: return T("Embedded controller, BIOS flash (SPI), SMBus, keyboard, touchpad, power button, fan, LEDs");
		case kAreaOther: return T("Nets whose names say nothing (N123 etc.) and that are not next to a recognised block");
		default: return "";
	}
}

// token at a word start: the character before it is not a letter (start, '_', '+', digit ...)
static bool HasToken(const std::string &u, const char *tok) {
	size_t len = strlen(tok);
	for (size_t pos = u.find(tok); pos != std::string::npos; pos = u.find(tok, pos + 1)) {
		if (pos == 0 || !isalpha((unsigned char)u[pos - 1])) return true;
	}
	(void)len;
	return false;
}

static bool AnyToken(const std::string &u, const char *const *list) {
	for (int k = 0; list[k]; k++)
		if (HasToken(u, list[k])) return true;
	return false;
}

uint32_t AreasOfName(const std::string &netName) {
	std::string u = Upper(netName);
	if (u.empty()) return 0;
	static const char *vram[] = {"FBA", "FBB", "FBC", "FBD", "FB_A", "FB_B", "FBVDD", "FB_VDD", "FB_VREF", "FB_CLAMP", "FB_CAL", "GDDR", "VRAM",
	                             "MVDD", "MVREF", "MDA", "MDB", "MAA", "MAB", "DQMA", "DQMB", "WCKA", "WCKB", "VMEM", nullptr};
	static const char *ram[]  = {"DDR", "DIMM", "MEM", "M_A_", "M_B_", "SA_", "SB_", "DQ", "CKE", "ODT", "DRAM", "VDDQ", "VTT", "VREFCA",
	                             "VREFDQ", "VREF_CA", "VREF_DQ", "SMDDR", "SM_VREF", "SO_DIMM", "SODIMM", nullptr};
	static const char *gpu[]  = {"NVVDD", "PEX", "PEG", "GC6", "DGFX", "GFX", "VDDC", "GPU_CORE", "VGA_CORE", "VCC_GFX", "NVDD", nullptr};
	static const char *gpuW[] = {"GPU", "VGA", "DGPU", "NV_", "DVGA", nullptr}; // weak: a block's prefix
	static const char *cpu[]  = {"VCCCORE", "VCC_CORE", "VCORE", "VCCIN", "VCCGT", "VCCSA", "VCC_SA", "VCCIO", "VCCST", "VCCPRIM", "VCCPLL", "VCCRTC",
	                             "VCC1P05", "V1P05", "VNN", "VCCGI", "VDDCR", "H_", "PECI", "SVID", "VIDSCLK", "VIDALERT", "VIDSOUT", "VR_SVID",
	                             "PLTRST", "XDP", "CFG", "PM_", "SUSCLK", "RTC", "SLP_", "SYS_PWROK", "PCH_PWROK", "DMI", "XTAL", "CLK_",
	                             "CLKOUT", "CLKIN", "SRTC", "INTRUDER", "THRMTRIP", "PROCHOT", "CATERR", "SUS_", "RSMRST", "DPWROK", nullptr};
	static const char *cpuW[] = {"CPU", "PCH", "SOC", "APU", "PROC", "FCH", nullptr};
	static const char *pwr[]  = {"+", "VIN", "PWR", "VCC", "VDD", "PGOOD", "PWRGD", "PG", "PWROK", "UGATE", "LGATE", "UG", "LG", "PHASE",
	                             "BOOT", "BST", "LX", "SNUB", "ALW", "AON", "VR_ON", "VR_EN", "SYSON", "SUSON", "MAINON", "VSUS", "1V8",
	                             "3V3", "5V", "1V05", "1V2", "B+", "VREG", "LDO", "ISEN", "CSN", "CSP", "VSEN", nullptr};
	static const char *chg[]  = {"BAT", "VBAT", "CHG", "CHARGE", "ACIN", "AC_IN", "ADP", "VADP", "DCIN", "DC_IN", "ACDET", "AC_DET", "ACOK",
	                             "AC_OK", "ACAV", "PSID", "CSIP", "CSIN", "CSOP", "CSON", "DCBATOUT", "BQ", nullptr};
	static const char *usb[]  = {"USB", "TYPEC", "TYPE_C", "TBT", "TB_", "CC1", "CC2", "VBUS", "SSRX", "SSTX", "PD_", "XHCI", "OTG", nullptr};
	static const char *disp[] = {"EDP", "LVDS", "HDMI", "DP_", "DPA", "DPB", "DPC", "DPD", "DDI", "LCD", "BKL", "BL_", "BLON", "BACKLIGHT",
	                             "PANEL", "INVT", "INV_", "ENVDD", "EN_VDD", "DDC", "HPD", "CRT", "TMDS", "CAM", "TXCLK", nullptr};
	static const char *aud[]  = {"HDA", "AZ_", "AUD", "SPK", "MIC", "HP_", "HPOUT", "HPL", "HPR", "CODEC", "LINE", "JACK", "DMIC",
	                             "AMP", "BEEP", "SPDIF", "EAPD", nullptr};
	static const char *stor[] = {"SATA", "M2", "SSD", "HDD", "NVME", "ODD", "SDIO", "SD_", "SDCARD", "CARD", "EMMC", "UFS", nullptr};
	static const char *net[]  = {"LAN", "WLAN", "WIFI", "WL_", "RJ45", "BT_", "GLAN", "MDI", "RTL", "WWAN", "CNVI", "RFKILL", "RF_KILL",
	                             nullptr};
	static const char *ec[]   = {"EC", "KSI", "KSO", "KB_", "KBC", "KBRST", "SPI", "SMB", "SMCLK", "SMDAT", "LPC", "ESPI", "LAD",
	                             "LFRAME", "TP_", "TPAD", "TOUCHPAD", "PS2", "LID", "PWRBTN", "PWR_BTN", "ON/OFF", "ONOFF", "NBSWON",
	                             "FAN", "THERM", "BIOS", "ROM", "SIO", "SERIRQ", "LED", nullptr};
	uint32_t a = 0;
	if (AnyToken(u, vram)) a |= 1u << kAreaVram;
	if (!(a & (1u << kAreaVram)) && AnyToken(u, ram)) a |= 1u << kAreaRam;
	if (AnyToken(u, gpu)) a |= 1u << kAreaGpu;
	if (AnyToken(u, cpu)) a |= 1u << kAreaCpu;
	if (AnyToken(u, chg)) a |= 1u << kAreaCharger;
	if (AnyToken(u, usb)) a |= 1u << kAreaUsb;
	if (AnyToken(u, disp)) a |= 1u << kAreaDisplay;
	if (AnyToken(u, aud)) a |= 1u << kAreaAudio;
	if (AnyToken(u, stor)) a |= 1u << kAreaStorage;
	if (AnyToken(u, net)) a |= 1u << kAreaNetwork;
	if (AnyToken(u, ec)) a |= 1u << kAreaEc;
	// "CPU_..." / "VGA_..." only say whose signal it is; a more specific word wins
	uint32_t specific = a;
	if (!(specific & ~(1u << kAreaGpu)) && AnyToken(u, gpuW)) a |= 1u << kAreaGpu;
	if (!(specific & ~(1u << kAreaCpu)) && AnyToken(u, cpuW)) a |= 1u << kAreaCpu;
	if (AnyToken(u, pwr) || LooksLikeRail(netName)) a |= 1u << kAreaPower;
	return a;
}

void BoardAnalysis::ClassifyAreas(Board *board) {
	const uint32_t kPwr = 1u << kAreaPower;
	for (auto &node : nodes_) {
		if (node.isGround) continue;
		for (Net *n : node.nets) node.areas |= AreasOfName(n->name);
		if (node.isRail) node.areas |= kPwr;
	}

	// laptop power section: parts named PU/PQ/PR/PC/PL/PD/PJ
	int pParts = 0;
	auto isPowerRef = [](const std::string &ref) {
		std::string p = RefPrefix(ref);
		return p.size() == 2 && p[0] == 'P' && strchr("UQRCLDJ", p[1]) != nullptr;
	};
	for (auto &c : board->Components())
		if (isPowerRef(c->name)) pParts++;
	if (pParts >= 20) {
		for (auto &node : nodes_) {
			if (node.isGround) continue;
			int all = 0, pw = 0;
			for (Net *n : node.nets)
				for (auto &pin : n->pins) {
					if (!pin->component || pin->component->is_dummy()) continue;
					all++;
					if (isPowerRef(pin->component->name)) pw++;
				}
			if (all > 0 && pw * 2 >= all) node.areas |= kPwr;
		}
	}

	// unnamed nets take the block of their neighbours: the other end of a 2-pin part, or the
	// main block(s) of a chip they are on. Two passes reach N-net -> resistor -> N-net -> chip.
	std::map<Component *, uint32_t> compAreas;
	auto nodeOf = [&](const std::shared_ptr<Pin> &p) -> int {
		if (!p->net) return -1;
		auto it = netToNode_.find(p->net->name);
		return it == netToNode_.end() ? -1 : it->second;
	};
	for (int pass = 0; pass < 2; pass++) {
		compAreas.clear();
		for (auto &c : board->Components()) {
			if (c->pins.size() < 3) continue;
			std::set<int> seen;
			int counted = 0, cnt[kAreaCount] = {0};
			for (auto &p : c->pins) {
				int ni = nodeOf(p);
				if (ni < 0 || nodes_[ni].isGround || !seen.insert(ni).second) continue;
				uint32_t a = nodes_[ni].areas;
				if (!a) continue;
				counted++;
				for (int k = 0; k < kAreaCount; k++)
					if (a & (1u << k)) cnt[k]++;
			}
			if (counted < 2) continue;
			uint32_t r = 0;
			// a hub (CPU/SoC, GPU) talks to many blocks: its own odd pins (straps, IDs, GPIOs) are its block
			int blocks = 0;
			for (int k = 0; k < kAreaCount; k++)
				if (k != kAreaPower && k != kAreaOther && cnt[k] >= 3) blocks++;
			if (blocks >= 4) {
				compAreas[c.get()] = (cnt[kAreaVram] > cnt[kAreaRam] || cnt[kAreaGpu] > cnt[kAreaCpu]) ? (1u << kAreaGpu) : (1u << kAreaCpu);
				continue;
			}
			int bestSig = 0;
			for (int k = 0; k < kAreaCount; k++)
				if (k != kAreaPower) bestSig = std::max(bestSig, cnt[k]);
			for (int k = 0; k < kAreaCount; k++) {
				if (k == kAreaPower) continue;
				if (cnt[k] >= 2 && cnt[k] * 10 >= counted * 3 && cnt[k] * 2 >= bestSig) r |= 1u << k;
			}
			if (!r && cnt[kAreaPower] * 2 >= counted) r = kPwr; // a regulator
			if (r) compAreas[c.get()] = r;
		}
		std::vector<uint32_t> add(nodes_.size(), 0);
		for (size_t i = 0; i < nodes_.size(); i++) {
			NodeInfo &node = nodes_[i];
			if (node.isGround || node.areas) continue;
			uint32_t a = 0;
			for (Net *n : node.nets)
				for (auto &pin : n->pins) {
					Component *c = pin->component.get();
					if (!c) continue;
					if (c->pins.size() == 2) {
						auto &other = c->pins[0] == pin ? c->pins[1] : c->pins[0];
						int oi      = nodeOf(other);
						// a pull-up to a rail says nothing about the block
						if (oi >= 0 && !nodes_[oi].isGround) a |= nodes_[oi].areas & ~kPwr;
					} else {
						auto it = compAreas.find(c);
						if (it != compAreas.end()) a |= it->second;
					}
				}
			add[i] = a;
		}
		for (size_t i = 0; i < nodes_.size(); i++)
			if (add[i]) {
				nodes_[i].areas       = add[i];
				nodes_[i].areaGuessed = true;
			}
	}

	for (auto &node : nodes_) {
		if (node.isGround) continue;
		if (!node.areas) node.areas = 1u << kAreaOther;
		if (node.nPins < 2) continue;
		for (int k = 0; k < kAreaCount; k++)
			if (node.areas & (1u << k)) areaCount_[k]++;
	}
}

// Pins the probe cannot reach: balls of a BGA (most pins inside the package outline) and pads
// inside any package (QFN thermal pad).
void BoardAnalysis::FindHiddenPins(Board *board) {
	hidden_.clear();
	hiddenWhere_.clear();
	for (auto &c : board->Components()) {
		size_t n = c->pins.size();
		if (n < 5 || KindOf(*c) == kPartConn) continue; // slot/connector contacts are reachable
		float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
		for (auto &p : c->pins) {
			minx = std::min(minx, p->position.x);
			maxx = std::max(maxx, p->position.x);
			miny = std::min(miny, p->position.y);
			maxy = std::max(maxy, p->position.y);
		}
		float w = maxx - minx, h = maxy - miny;
		if (w < 1 || h < 1) continue; // a single row: connector, SOT, header
		// a pad is on the edge if it is within a quarter of the mean pitch of the outline
		float pitch = std::sqrt(w * h / (float)n);
		float tol   = std::max(2.0f, pitch * 0.6f);
		std::vector<const Pin *> inner;
		for (auto &p : c->pins) {
			float d = std::min(std::min(p->position.x - minx, maxx - p->position.x), std::min(p->position.y - miny, maxy - p->position.y));
			if (d > tol) inner.push_back(p.get());
		}
		if (inner.size() * 4 >= n && n >= 16) {
			for (auto &p : c->pins) hidden_.insert(p.get()); // BGA: even the outer balls are under the package
		} else {
			for (auto p : inner) hidden_.insert(p);
		}
		for (auto &p : c->pins)
			if (hidden_.count(p.get())) hiddenWhere_.insert(c->name + "." + p->number);
	}
}

float BoardAnalysis::ProbeScore(const Pin &pin) const {
	if (hidden_.count(&pin)) return 2;
	if (pin.type == Pin::kPinTypeTestPad) return 100 + std::min(pin.diameter, 30.0f) / 10.0f;
	if (pin.type == Pin::kPinTypeVia) return 50 + std::min(pin.diameter, 30.0f) / 10.0f;
	float s = 30;
	if (pin.component) {
		PartKind k = KindOf(*pin.component);
		size_t np  = pin.component->pins.size();
		if (k == kPartTestPoint)
			s = 100;
		else if ((k == kPartCap || k == kPartRes) && np == 2)
			s = 80;
		else if (np <= 3)
			s = 60;
		else if (k == kPartConn)
			s = 40;
		else
			s = 20 - std::min<float>(8, np / 20.0f);
	}
	return s + std::min(pin.diameter, 30.0f) / 10.0f;
}

void BoardAnalysis::Clear() {
	nodes_.clear();
	netToNode_.clear();
	for (int k = 0; k < kAreaCount; k++) areaCount_[k] = 0;
}

NodeInfo *BoardAnalysis::NodeOfNet(const std::string &netName) {
	int i = NodeIndexOfNet(netName);
	return i < 0 ? nullptr : &nodes_[i];
}

int BoardAnalysis::NodeIndexOfNet(const std::string &netName) const {
	auto it = netToNode_.find(netName);
	return it == netToNode_.end() ? -1 : it->second;
}

void BoardAnalysis::Build(Board *board) {
	Clear();
	if (!board) return;
	auto &nets = board->Nets();

	// union-find over nets, joined through 2-pin "link" parts
	std::map<Net *, Net *> parent;
	std::function<Net *(Net *)> find = [&](Net *n) -> Net * {
		Net *p = parent[n];
		if (p == n) return n;
		Net *r    = find(p);
		parent[n] = r;
		return r;
	};
	for (auto &n : nets) parent[n.get()] = n.get();
	for (auto &c : board->Components()) {
		if (c->pins.size() != 2) continue;
		PartKind kind = KindOf(*c);
		bool link     = kind == kPartLink;
		if (kind == kPartRes) {
			float r = PartValue(*c, kind);
			link    = r >= 0 && r < 1.0f; // 0-ohm jumpers and current-sense shunts
		}
		if (!link) continue;
		Net *a = c->pins[0]->net, *b = c->pins[1]->net;
		if (!a || !b || a == b || !parent.count(a) || !parent.count(b)) continue;
		Net *ra = find(a), *rb = find(b);
		if (ra != rb) parent[ra] = rb;
	}

	std::map<Net *, int> rootIndex;
	for (auto &n : nets) {
		Net *net = n.get();
		if (is_prefix(std::string("UNCONNECTED"), net->name) || net->name.empty()) continue;
		Net *r = find(net);
		int idx;
		auto it = rootIndex.find(r);
		if (it == rootIndex.end()) {
			idx          = (int)nodes_.size();
			rootIndex[r] = idx;
			nodes_.push_back(NodeInfo());
		} else
			idx = it->second;
		nodes_[idx].nets.push_back(net);
		netToNode_[net->name] = idx;
	}

	for (auto &node : nodes_) {
		Net *best = nullptr;
		for (Net *n : node.nets) {
			if (!best || n->pins.size() > best->pins.size()) best = n;
			if (n->is_ground || LooksLikeGround(n->name)) node.isGround = true;
			if (LooksLikeRail(n->name)) node.isRail = true;
		}
		node.name = best ? best->name : "";
	}

	// count parts per node
	for (auto &node : nodes_) {
		std::multiset<std::string> topo;
		bool topoNonTrivial = false;
		for (Net *n : node.nets) {
			for (auto &pin : n->pins) {
				node.nPins++;
				if (pin->type == Pin::kPinTypeTestPad || pin->type == Pin::kPinTypeVia || !pin->component) {
					node.nTP++;
					continue;
				}
				Component &c = *pin->component;
				PartKind k   = KindOf(c);
				switch (k) {
					case kPartRes: {
						float rv = PartValue(c, k);
						if (c.pins.size() == 2 && rv >= 0 && rv < 1.0f) break; // jumper: part of the node
						node.nRes++;
						if (c.pins.size() == 2) {
							auto &other = c.pins[0] == pin ? c.pins[1] : c.pins[0];
							if (other->net && (other->net->is_ground || LooksLikeGround(other->net->name))) {
								node.resToGround = true;
								if (rv >= 0 && (node.rGround < 0 || rv < node.rGround)) node.rGround = rv;
							}
						}
						break;
					}
					case kPartCap: {
						node.nCap++;
						float cv = PartValue(c, k);
						if (cv > 0)
							node.capTotal += cv;
						else
							node.capUnknown++;
						break;
					}
					case kPartLink: break; // the other side is part of this node
					case kPartSemi: node.nSemi++; break;
					case kPartConn: node.nConn++; break;
					case kPartTestPoint: node.nTP++; break;
					default: node.nOther++; break;
				}
				if (k != kPartLink) {
					std::string e = RefPrefix(c.name) + std::to_string(c.pins.size());
					if (c.pins.size() > 2) {
						e += ":" + pin->number;
						topoNonTrivial = true;
					}
					topo.insert(e);
				}
			}
		}
		if (topoNonTrivial) {
			for (auto &e : topo) node.topoKey += e + "|";
		}
		node.nameKey = NameKey(node.name);
		node.pairKey = PairKey(node.name);
		if (node.nCap >= 4 || node.capTotal >= 2e-6f) node.isRail = true;
	}

	// expected classes
	for (auto &node : nodes_) {
		uint32_t e = 0;
		std::string t;
		auto add = [&](CurveClass c) { e |= (1u << c); };
		if (node.isGround) {
			add(kClassShort);
			t = T("ground (reference)");
		} else if (node.nRes + node.nCap + node.nSemi + node.nConn + node.nOther == 0) {
			add(kClassOpen);
			t = T("nothing but test pads -> open");
		} else if (node.nSemi + node.nRes + node.nCap == 0 && node.nConn > 0) {
			e = 0; // only a connector: goes off-board, no prediction
			t = T("connector only -> no prediction");
		} else if (node.nOther > 0 && node.nSemi + node.nRes + node.nCap == 0) {
			e = 0;
			t = T("unknown parts -> no prediction");
		} else {
			if (node.nSemi > 0) {
				add(kClassDiode);
				add(kClassDiodeCap);
				add(kClassNonlinear);
				t += T("IC/semi pins -> diode knees");
			}
			if (node.nCap > 0) {
				add(kClassCapacitive);
				add(kClassRC);
				if (node.nSemi > 0) add(kClassDiodeCap);
				if (!t.empty()) t += ", ";
				t += std::to_string(node.nCap) + T(" cap(s) -> loop");
			}
			if (node.isRail) {
				add(kClassShort);
				add(kClassCapacitive);
				add(kClassRC);
				if (!t.empty()) t += ", ";
				t += T("power rail -> may look like a short (big caps)");
			}
			if (node.nRes > 0) {
				add(kClassResistive);
				add(kClassRC);
				add(kClassNonlinear);
				add(kClassCapacitive);
				add(kClassDiodeCap);
				if (node.resToGround) {
					add(kClassShort); // could be a 0-ohm / small pull-down
					if (!t.empty()) t += ", ";
					t += T("resistor to GND -> straight line");
				} else {
					if (!t.empty()) t += ", ";
					t += T("series resistor(s) -> softened curve of what is behind");
				}
			}
			if (node.nConn > 0 || node.nOther > 0) {
				// off-board or unknown parts: open is fine too
				add(kClassOpen);
			}
		}
		// numbers from the BOM, when the boardview has them
		if (!node.isGround && (node.capTotal > 0 || node.rGround >= 0)) {
			char b[96];
			if (node.capTotal > 0) {
				snprintf(b, sizeof(b), T("; C total %s%s"), FormatFarads(node.capTotal).c_str(), node.capUnknown ? "+" : "");
				t += b;
				// 100 Hz: >2 uF is < 800 ohm, looks like a short on 10k
				if (node.capTotal >= 2e-6f) e |= (1u << kClassShort);
				// < 10 nF is > 160 kOhm: almost open on 1k/10k
				if (node.capTotal < 10e-9f && node.nSemi == 0 && node.nRes == 0 && !node.capUnknown) e |= (1u << kClassOpen);
			}
			if (node.rGround >= 0) {
				snprintf(b, sizeof(b), T("; R to GND %s"), FormatOhms(node.rGround).c_str());
				t += b;
				if (node.rGround > 300e3f && node.nSemi == 0 && node.nCap == 0) e |= (1u << kClassOpen);
			}
		}
		node.expected     = e;
		node.expectedText = t;
	}

	ClassifyAreas(board);

	// probe pin candidates: test pads, then passives, then vias, then the rest; never under a package
	FindHiddenPins(board);
	for (auto &node : nodes_) {
		std::vector<std::pair<float, std::shared_ptr<Pin>>> cand;
		std::set<Component *> semis;
		for (Net *n : node.nets) {
			bool mainNet = n->name == node.name;
			for (auto &pin : n->pins) {
				float s = ProbeScore(*pin);
				if (mainNet && s >= kUnreachable) s += 5;
				cand.push_back(std::make_pair(s, pin));
				if (pin->component && KindOf(*pin->component) == kPartSemi) semis.insert(pin->component.get());
			}
		}
		node.onlyBigChip = !semis.empty();
		for (Component *c : semis)
			if (c->pins.size() < 100) node.onlyBigChip = false;
		std::stable_sort(cand.begin(), cand.end(), [](const std::pair<float, std::shared_ptr<Pin>> &a, const std::pair<float, std::shared_ptr<Pin>> &b) {
			return a.first > b.first;
		});
		for (size_t k = 0; k < cand.size() && k < 8; k++) {
			node.probePins.push_back(cand[k].second);
			node.probeScore.push_back(cand[k].first);
		}
	}
	// VITESTER_DUMP=1: print what the analysis made of the board (debugging new formats)
	if (getenv("VITESTER_DUMP")) {
		std::map<std::string, int> other;
		std::map<int, int> kinds;
		for (auto &c : board->Components()) {
			PartKind k = KindOf(*c);
			kinds[k]++;
			if (k == kPartOther || k == kPartUnknown) other[RefPrefix(c->name)]++;
		}
		fprintf(stderr, "[vitester] %zu nodes\n", nodes_.size());
		for (auto &k : kinds) fprintf(stderr, "[vitester] kind %-22s %d\n", KindName((PartKind)k.first), k.second);
		for (auto &o : other) fprintf(stderr, "[vitester] other prefix %s: %d\n", o.first.c_str(), o.second);
		int withC = 0, withR = 0, rails = 0, gnd = 0, noPred = 0;
		for (auto &n : nodes_) {
			withC += n.capTotal > 0;
			withR += n.rGround >= 0;
			rails += n.isRail;
			gnd += n.isGround;
			noPred += n.expected == 0;
		}
		for (int k = 0; k < kAreaCount; k++) {
			int guessed = 0;
			std::string sample;
			int ns = 0;
			for (auto &n : nodes_)
				if (!n.isGround && n.nPins >= 2 && (n.areas & (1u << k))) {
					guessed += n.areaGuessed;
					if (ns < 12 && (!n.areaGuessed || getenv("VITESTER_DUMP")[0] == '2')) {
						sample += n.name + " ";
						ns++;
					}
				}
			fprintf(stderr, "[vitester] area %-26s %4d (guessed %d): %s\n", AreaName(k), areaCount_[k], guessed, sample.c_str());
		}
		{
			std::map<std::string, int> perComp;
			for (auto p : hidden_)
				if (p->component) perComp[p->component->name]++;
			std::string big;
			for (auto &kv : perComp)
				if (kv.second >= 20) big += kv.first + "(" + std::to_string(kv.second) + ") ";
			int bad = 0;
			std::string ex;
			for (auto &n : nodes_)
				if (!n.isGround && !n.probeScore.empty() && n.probeScore[0] < kUnreachable) {
					if (bad++ < 15) ex += n.name + " ";
				}
			fprintf(stderr, "[vitester] hidden pins %d, packages: %s\n[vitester] nets with no reachable point: %d: %s\n", (int)hidden_.size(), big.c_str(), bad, ex.c_str());
		}
		fprintf(stderr, "[vitester] ground %d, rails %d, with C value %d, with R-to-GND value %d, no prediction %d\n", gnd, rails, withC, withR, noPred);
		for (auto &n : nodes_)
			if (n.name == "RTC_VCC" || n.name == "+3VALW" || n.name == "HDA_SDIN0" || n.name == "+5VS_HDD")
				fprintf(stderr, "[vitester] %s: nets %zu R%d C%d S%d conn%d tp%d other%d C=%g R=%g -> %s\n", n.name.c_str(), n.nets.size(), n.nRes, n.nCap,
				        n.nSemi, n.nConn, n.nTP, n.nOther, n.capTotal, n.rGround, n.expectedText.c_str());
	}

}

} // namespace Tester
