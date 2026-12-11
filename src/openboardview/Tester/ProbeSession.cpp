#include "ProbeSession.h"
#include "Lang.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>

namespace Tester {

const Curve *Measurement::Best(const Calibration &cal) const {
	const Curve *best = nullptr;
	float bs          = -1;
	for (auto &kv : curves) {
		float s = Analyse(kv.second, cal).score;
		if (s > bs) {
			bs   = s;
			best = &kv.second;
		}
	}
	return best;
}

float MeasDistance(const Measurement &a, const Measurement &b, const Calibration &cal, int *worstRange) {
	float worst = -1;
	for (auto &kv : a.curves) {
		const Curve *o = b.OnRange(kv.first);
		if (!o) continue;
		float d = Distance(kv.second, *o, cal);
		if (d > worst) {
			worst = d;
			if (worstRange) *worstRange = kv.first;
		}
	}
	return worst;
}

static void WriteArr(std::ostream &o, char tag, const std::vector<float> &v) {
	o << tag;
	char buf[32];
	for (float x : v) {
		snprintf(buf, sizeof(buf), " %.5g", x);
		o << buf;
	}
	o << "\n";
}

static std::vector<float> ReadArr(const std::string &s) {
	std::vector<float> v;
	std::istringstream in(s);
	float x;
	while (in >> x) v.push_back(x);
	return v;
}

static std::vector<std::string> SplitTabs(const std::string &s) {
	std::vector<std::string> out;
	size_t p = 0;
	for (;;) {
		size_t t = s.find('\t', p);
		out.push_back(s.substr(p, t == std::string::npos ? std::string::npos : t - p));
		if (t == std::string::npos) break;
		p = t + 1;
	}
	return out;
}

// One "M" block per net and range:
//   M <net> <part.pin> <range> <amp> <freq> <unix time>
//   V/I/A <64 values>
bool ProbeSession::Save(const std::string &path, std::string &error) {
	std::ofstream o(path.c_str(), std::ios::binary);
	if (!o) {
		error = std::string(T("cannot write")) + " " + path;
		return false;
	}
	o << "VITEST 2\n";
	o << "BOARD\t" << boardFile << "\n";
	for (auto &kv : meas) {
		const Measurement &m = kv.second;
		for (auto &c : m.curves) {
			o << "M\t" << m.node << "\t" << m.where << "\t" << c.second.range << "\t" << c.second.amp << "\t" << c.second.freq << "\t" << m.time
			  << "\n";
			WriteArr(o, 'V', c.second.v);
			WriteArr(o, 'I', c.second.i);
			WriteArr(o, 'A', c.second.va);
		}
	}
	if (!o) {
		error = std::string(T("write error")) + " " + path;
		return false;
	}
	dirty = false;
	return true;
}

bool ProbeSession::Load(const std::string &path, std::string &error) {
	std::ifstream in(path.c_str(), std::ios::binary);
	if (!in) {
		error = std::string(T("cannot open")) + " " + path;
		return false;
	}
	std::string line;
	if (!std::getline(in, line) || line.compare(0, 6, "VITEST") != 0) {
		error = path + ": " + T("not a V-I tester session");
		return false;
	}
	meas.clear();
	Curve *cur = nullptr;
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.empty()) continue;
		if (line.compare(0, 6, "BOARD\t") == 0) {
			boardFile = line.substr(6);
		} else if (line.compare(0, 2, "M\t") == 0) {
			auto f = SplitTabs(line);
			cur    = nullptr;
			if (f.size() < 7) continue;
			int range = atoi(f[3].c_str());
			if (range < 1 || range > 3) continue;
			Measurement &m = meas[f[1]];
			m.node         = f[1];
			m.where        = f[2];
			m.time         = atoll(f[6].c_str());
			Curve &c       = m.curves[range];
			c              = Curve();
			c.range        = range;
			c.amp          = atoi(f[4].c_str());
			c.freq         = (float)atof(f[5].c_str());
			cur            = &c;
		} else if (cur && line.size() > 1 && line[1] == ' ') {
			if (line[0] == 'V') cur->v = ReadArr(line.substr(2));
			if (line[0] == 'I') cur->i = ReadArr(line.substr(2));
			if (line[0] == 'A') cur->va = ReadArr(line.substr(2));
		}
	}
	for (auto it = meas.begin(); it != meas.end();) {
		auto &cs = it->second.curves;
		for (auto c = cs.begin(); c != cs.end();) {
			if (c->second.v.size() != c->second.i.size() || c->second.v.empty())
				c = cs.erase(c);
			else {
				if (c->second.va.size() != c->second.v.size()) c->second.va = c->second.v;
				++c;
			}
		}
		if (cs.empty())
			it = meas.erase(it);
		else
			++it;
	}
	dirty = false;
	return true;
}

static std::string Pct(float d) {
	char b[32];
	snprintf(b, sizeof(b), "%.0f%%", d);
	return b;
}

static const char *RangeName(int r) {
	static const char *n[] = {"-", "1k", "10k", "100k"};
	return (r >= 0 && r <= 3) ? n[r] : "?";
}

// cut at a character boundary (UTF-8), so a long Ukrainian text does not end in a broken letter
static std::string Clip(const std::string &s, size_t maxBytes) {
	if (s.size() <= maxBytes) return s;
	size_t n = maxBytes;
	while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
	return s.substr(0, n) + "...";
}

static void Add(std::vector<Finding> &out, const std::string &node, int sev, const std::string &what) {
	Finding f;
	f.node     = node;
	f.severity = sev;
	f.what     = what;
	out.push_back(f);
}

std::vector<Finding> AnalyseSession(BoardAnalysis &board, const ProbeSession &s, const ProbeSession *ref, const Calibration &cal,
                                    const AnalysisSettings &set) {
	std::vector<Finding> out;
	char b[1200];

	// similar nets: same name pattern, the other half of a differential pair, same parts/pins
	std::map<std::string, std::vector<const Measurement *>> groups;
	for (auto &kv : s.meas) {
		NodeInfo *node = board.NodeOfNet(kv.first);
		if (!node || node->isGround) continue;
		if (!node->nameKey.empty()) groups[std::string(T("name")) + " " + node->nameKey].push_back(&kv.second);
		if (!node->pairKey.empty()) groups[std::string(T("pair")) + " " + node->pairKey].push_back(&kv.second);
		if (!node->topoKey.empty()) groups[std::string(T("parts")) + " " + node->topoKey].push_back(&kv.second);
	}
	// "twins": similar nets that measured the same. A fault is usually one of a kind; the same
	// curve on several similar nets is how the board is made (straps tied to GND, unused lanes...)
	std::map<std::string, std::set<std::string>> twins;
	for (auto &g : groups)
		for (size_t a = 0; a < g.second.size(); a++)
			for (size_t k = a + 1; k < g.second.size(); k++) {
				float d = MeasDistance(*g.second[a], *g.second[k], cal);
				if (d >= 0 && d < set.groupWarn * 0.75f) {
					twins[g.second[a]->node].insert(g.second[k]->node);
					twins[g.second[k]->node].insert(g.second[a]->node);
				}
			}
	auto twinText = [&](const std::string &n) {
		auto it = twins.find(n);
		if (it == twins.end() || it->second.empty()) return std::string();
		std::string names;
		int k = 0;
		for (auto &t : it->second) {
			if (k++ == 3) {
				names += ", ...";
				break;
			}
			if (k > 1) names += ", ";
			names += t;
		}
		char t[600];
		snprintf(t, sizeof(t), T("The same on %d similar nets (%s): probably how the board is made. Compare with a good board."), (int)it->second.size(),
		         names.c_str());
		return std::string(t);
	};

	// 1. prediction from the topology, judged on the range that shows the most
	for (auto &kv : s.meas) {
		const Measurement &m = kv.second;
		NodeInfo *node       = board.NodeOfNet(m.node);
		const Curve *best    = m.Best(cal);
		if (!best || !node || node->isGround) continue;
		CurveFeatures F = Analyse(*best, cal);
		if (F.cls == kClassNone || node->Accepts(F.cls)) continue;
		std::string same = twinText(m.node);
		int sev;
		if (F.cls == kClassShort) {
			if (node->onlyBigChip) {
				snprintf(b, sizeof(b), T("SHORT to GND on a pin of a big chip (CPU/PCH/GPU), expected: %s. Some of their pins are tied to ground inside the package (CFG straps, RCOMP, SKTOCC, sense lines): check the datasheet or a good board. If not - the chip or a part on this net is shorted."),
				         node->expectedText.c_str());
				sev = 2;
			} else {
				snprintf(b, sizeof(b), T("SHORT, but expected: %s. Look for a shorted part on this net."), node->expectedText.c_str());
				sev = 3;
			}
		} else if (F.cls == kClassOpen && board.HiddenWhere(m.where)) {
			snprintf(b, sizeof(b), T("OPEN, but it was recorded on %s, a pin under the chip: the probe could not touch it. Measure again on a reachable point (via, passive) of this net."), m.where.c_str());
			sev = 1;
		} else if (F.cls == kClassOpen) {
			snprintf(b, sizeof(b), T("OPEN, but expected: %s. Did the probe touch the pad? Otherwise: broken trace / lifted pin / missing part."), node->expectedText.c_str());
			sev = node->nSemi == 0 ? 2 : node->onlyBigChip ? 2 : 3;
		} else if (F.cls == kClassResistive && node->nRes == 0) {
			snprintf(b, sizeof(b), T("straight line (%s) where no resistor exists: leaky / damaged IC pin?"), F.summary.c_str());
			sev = 2;
		} else {
			snprintf(b, sizeof(b), T("measured %s (%s), expected: %s"), ClassShortName(F.cls), F.summary.c_str(), node->expectedText.c_str());
			sev = 1;
		}
		std::string what = b;
		if (!same.empty()) {
			what += " " + same;
			sev = 1;
		}
		Add(out, m.node, sev, what);
	}

	// 1b. values from the BOM (TVW): a single kind of part on the node, compare the number
	for (auto &kv : s.meas) {
		const Measurement &m = kv.second;
		NodeInfo *node       = board.NodeOfNet(m.node);
		const Curve *best    = m.Best(cal);
		if (!best || !node || node->isGround || node->nSemi > 0) continue;
		CurveFeatures F = Analyse(*best, cal);
		if (F.cls == kClassCapacitive && F.c > 0 && node->capTotal > 0 && !node->capUnknown && node->nRes == 0) {
			float ratio = F.c / node->capTotal;
			if (ratio < 0.4f || ratio > 2.5f) {
				snprintf(b, sizeof(b), T("measured ~%s, the board has %s of capacitors here: %s"), FormatFarads(F.c).c_str(),
				         FormatFarads(node->capTotal).c_str(), ratio < 1 ? T("missing / cracked capacitor?") : T("extra capacitance / leak?"));
				Add(out, m.node, 2, b);
			}
		}
		if (F.cls == kClassResistive && F.r > 0 && node->rGround > 0 && node->nCap == 0 && node->nRes == 1) {
			float ratio = F.r / node->rGround;
			if (ratio < 0.5f || ratio > 2.0f) {
				snprintf(b, sizeof(b), T("measured ~%s to GND, the resistor is %s: %s"), FormatOhms(F.r).c_str(), FormatOhms(node->rGround).c_str(),
				         ratio < 1 ? T("something else leaks to GND") : T("resistor open / bad joint?"));
				Add(out, m.node, 2, b);
			}
		}
	}

	// 2. reference board, every common range
	if (ref) {
		for (auto &kv : s.meas) {
			const Measurement *r = ref->Get(kv.first);
			if (!r) continue;
			int wr  = 0;
			float d = MeasDistance(kv.second, *r, cal, &wr);
			if (d < set.refWarn) continue;
			const Curve *now = kv.second.OnRange(wr), *good = r->OnRange(wr);
			std::string sa = now ? Analyse(*now, cal).summary : "", sb = good ? Analyse(*good, cal).summary : "";
			snprintf(b, sizeof(b), T("differs from the good board by %s on %s (now %s, good: %s)"), Pct(d).c_str(), RangeName(wr), sa.c_str(),
			         sb.c_str());
			Add(out, kv.first, d >= set.refFault ? 3 : 2, b);
		}
	}

	// 3. similar nets compared with their median, per range; only nets that have no twin
	std::map<std::string, float> worst;
	std::map<std::string, std::string> worstText;
	for (auto &g : groups) {
		if (g.second.size() < 3) continue;
		for (int range = 1; range <= 3; range++) {
			std::map<int, int> ampCount;
			for (auto m : g.second)
				if (const Curve *c = m->OnRange(range)) ampCount[c->amp]++;
			if (ampCount.empty()) continue;
			int amp = std::max_element(ampCount.begin(), ampCount.end(), [](const std::pair<const int, int> &a, const std::pair<const int, int> &b) {
				          return a.second < b.second;
			          })->first;
			std::vector<const Curve *> cs;
			std::vector<const Measurement *> ms;
			for (auto m : g.second) {
				const Curve *c = m->OnRange(range);
				if (c && c->amp == amp) {
					cs.push_back(c);
					ms.push_back(m);
				}
			}
			if (cs.size() < 3) continue;
			Curve med = MedianCurve(cs);
			std::vector<float> d(cs.size());
			for (size_t k = 0; k < cs.size(); k++) d[k] = Distance(*cs[k], med, cal);
			std::vector<float> sorted = d;
			std::sort(sorted.begin(), sorted.end());
			float thresh = std::max(set.groupWarn, 3.0f * sorted[sorted.size() / 2]);
			for (size_t k = 0; k < cs.size(); k++) {
				if (d[k] < 0 || d[k] < thresh) continue;
				const std::string &n = ms[k]->node;
				if (twins.count(n)) continue; // another similar net looks the same: a subgroup, not a fault
				if (d[k] > worst[n]) {
					worst[n]        = d[k];
					std::string key = g.first;
					key             = Clip(key, 48);
					snprintf(b, sizeof(b), T("differs by %s from %d similar nets on %s (%s)"), Pct(d[k]).c_str(), (int)cs.size() - 1, RangeName(range),
					         key.c_str());
					worstText[n] = b;
				}
			}
		}
	}
	for (auto &w : worst) Add(out, w.first, 2, worstText[w.first]);
	for (auto &f : out) f.what = Clip(f.what, 1000);

	std::stable_sort(out.begin(), out.end(), [](const Finding &a, const Finding &b) {
		if (a.severity != b.severity) return a.severity > b.severity;
		return a.node < b.node;
	});
	return out;
}

} // namespace Tester
