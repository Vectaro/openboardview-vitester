#pragma once

// Measured curves of one board (keyed by node name), saved next to the boardview as <board>.vitest.
// Each net can have a curve on every range (1k / 10k / 100k). A session from a known-good board
// of the same model can be loaded as the reference.

#include "NetAnalysis.h"
#include "ViCurve.h"

#include <map>
#include <string>
#include <vector>

namespace Tester {

struct Measurement {
	std::string node;  // representative net name
	std::string where; // part.pin the probe was on
	std::map<int, Curve> curves; // by range 1..3
	long long time = 0;

	// the range that shows the most (curve neither flat nor vertical)
	const Curve *Best(const Calibration &cal) const;
	const Curve *OnRange(int r) const {
		auto it = curves.find(r);
		return it == curves.end() ? nullptr : &it->second;
	}
};

// Largest difference over the ranges both measurements have, -1 if none is comparable.
float MeasDistance(const Measurement &a, const Measurement &b, const Calibration &cal, int *worstRange = nullptr);

class ProbeSession {
  public:
	std::map<std::string, Measurement> meas;
	std::string boardFile;
	bool dirty = false;

	bool Save(const std::string &path, std::string &error);
	bool Load(const std::string &path, std::string &error);
	void Clear() {
		meas.clear();
		dirty = false;
	}
	const Measurement *Get(const std::string &node) const {
		auto it = meas.find(node);
		return it == meas.end() ? nullptr : &it->second;
	}
};

struct Finding {
	std::string node;
	int severity = 0; // 3 = likely fault, 2 = suspicious, 1 = check
	std::string what;
};

struct AnalysisSettings {
	float refWarn   = 10.0f; // % distance to the good board
	float refFault  = 25.0f;
	float groupWarn = 12.0f; // % distance to the median of similar nets
};

// Checks every measured node against: the topology prediction, the BOM values, the reference
// board and similar nets.
std::vector<Finding> AnalyseSession(BoardAnalysis &board, const ProbeSession &s, const ProbeSession *ref, const Calibration &cal,
                                    const AnalysisSettings &set);

} // namespace Tester
