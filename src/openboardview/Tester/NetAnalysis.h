#pragma once

// What a net "should" look like on a V-I tester, judged only from the boardview topology.
// Boardviews have no part values and nothing about IC internals, so the prediction is a set of
// acceptable curve classes, not an exact curve. Nets joined through inductors / ferrites / fuses /
// 0-ohm links are one DC node and are analysed (and probed) once.

#include "../Board.h"
#include "ViCurve.h"

#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>

namespace Tester {

enum PartKind { kPartUnknown = 0, kPartRes, kPartCap, kPartLink, kPartSemi, kPartConn, kPartTestPoint, kPartOther };

PartKind KindOf(const Component &c);
// Value from the part's BOM text (TVW and some other formats): ohms for resistors, farads for
// capacitors. Returns a negative number if unknown.
float PartValue(const Component &c, PartKind kind);
const char *KindName(PartKind k);
std::string RefPrefix(const std::string &refdes);
bool LooksLikeGround(const std::string &netName);
bool LooksLikeRail(const std::string &netName);

// Functional blocks of a board ("areas"), guessed from net names and the parts around them.
// A net can belong to several (a VRAM supply is both kAreaVram and kAreaPower).
enum Area {
	kAreaCpu = 0,
	kAreaRam,
	kAreaGpu,
	kAreaVram,
	kAreaPower,
	kAreaCharger,
	kAreaUsb,
	kAreaDisplay,
	kAreaAudio,
	kAreaStorage,
	kAreaNetwork,
	kAreaEc,
	kAreaOther, // nothing recognised
	kAreaCount
};
const char *AreaName(int area);        // translated
const char *AreaHint(int area);        // translated, what is in it
uint32_t AreasOfName(const std::string &netName); // name rules only

struct NodeInfo {
	std::string name;                 // representative net (most pins)
	std::vector<Net *> nets;          // all nets of this DC node
	int nRes = 0, nCap = 0, nSemi = 0, nConn = 0, nTP = 0, nOther = 0, nPins = 0;
	bool isGround   = false;
	bool isRail     = false;
	bool resToGround = false;
	float capTotal  = 0;   // farads, sum of the capacitors with a known value (TVW etc.)
	int capUnknown  = 0;   // capacitors without a value
	float rGround   = -1;  // smallest known resistor straight to GND, ohms
	uint32_t expected = 0;            // bit (1 << CurveClass) per acceptable class; 0 = no prediction
	std::string expectedText;
	std::string nameKey;              // name with numbers replaced by '#', empty if no digits
	std::string pairKey;              // nameKey with the _P/_N of a differential pair merged, empty if no pair suffix
	std::string topoKey;              // part kinds/pin numbers on the net, empty if trivial
	std::vector<std::shared_ptr<Pin>> probePins; // best first
	std::vector<float> probeScore;    // same order: how convenient (ProbeScore)
	bool onlyBigChip = false;         // the only semiconductors on it are big chips (CPU/PCH/GPU, >= 100 pins)
	uint32_t areas = 0;               // bit (1 << Area)
	bool areaGuessed = false;         // areas taken from the neighbours, not from the name

	bool Accepts(CurveClass c) const { return expected == 0 || (expected & (1u << c)); }
};

class BoardAnalysis {
  public:
	void Build(Board *board);
	void Clear();
	bool Empty() const { return nodes_.empty(); }

	std::vector<NodeInfo> &Nodes() { return nodes_; }
	NodeInfo *NodeOfNet(const std::string &netName);
	int NodeIndexOfNet(const std::string &netName) const;
	int AreaCount(int area) const { return area >= 0 && area < kAreaCount ? areaCount_[area] : 0; }
	// how convenient a pin is for the probe: 100 test pad, 80 pad of a 2-pin passive, 50 via ...
	// below kUnreachable: under a package (BGA ball, thermal pad), the probe cannot touch it
	float ProbeScore(const Pin &pin) const;
	static constexpr float kUnreachable = 10.0f;
	// "UC1.DA31" (as saved in a session) is a pin under a package
	bool HiddenWhere(const std::string &where) const { return hiddenWhere_.count(where) != 0; }

  private:
	std::vector<NodeInfo> nodes_;
	std::map<std::string, int> netToNode_;
	int areaCount_[kAreaCount] = {0};
	std::set<const Pin *> hidden_;     // pins under a package
	std::set<std::string> hiddenWhere_; // the same as "PART.PIN"
	void FindHiddenPins(Board *board);
	void ClassifyAreas(Board *board);
};

} // namespace Tester
