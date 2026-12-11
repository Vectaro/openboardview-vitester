#include "ViCurve.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Tester {

static const float kPi = 3.14159265358979f;

const char *ClassName(CurveClass c) {
	switch (c) {
		case kClassOpen: return T("Open (no current)");
		case kClassShort: return T("Short / very low impedance");
		case kClassResistive: return T("Resistive");
		case kClassCapacitive: return T("Capacitive");
		case kClassRC: return T("Resistive + capacitive");
		case kClassDiode: return T("Diode");
		case kClassDiodeCap: return T("Diode + capacitance");
		case kClassNonlinear: return T("Semiconductor (two-sided knee)");
		default: return "-";
	}
}

bool Calibration::offsetB(int r, float &off) const {
	if (zeroValid(r)) {
		off = zeroB[r] - zeroA[r];
		return true;
	}
	for (int k = 1; k < 4; k++)
		if (zeroValid(k)) {
			off = zeroB[k] - zeroA[k];
			return true;
		}
	return false;
}

const char *ClassShortName(CurveClass c) {
	switch (c) {
		case kClassOpen: return "OPEN";
		case kClassShort: return "SHORT";
		case kClassResistive: return "R";
		case kClassCapacitive: return "C";
		case kClassRC: return "RC";
		case kClassDiode: return "DIODE";
		case kClassDiodeCap: return "DIODE+C";
		case kClassNonlinear: return "SEMI";
		default: return "-";
	}
}

float Curve::VPeak() const {
	float m = 0;
	for (float x : va) m = std::max(m, std::fabs(x));
	return m;
}

float Curve::IShort(float rs) const {
	return rs > 0 ? VPeak() / rs * 1000.0f : 0;
}

static float Mean(const std::vector<float> &v) {
	if (v.empty()) return 0;
	double s = 0;
	for (float x : v) s += x;
	return (float)(s / v.size());
}

Curve ToCurve(const RawFrame &f, const Calibration &cal) {
	Curve c;
	c.range = f.range;
	c.amp   = f.amp;
	c.freq  = f.freq;
	size_t n = std::min(f.a.size(), f.b.size());
	// VA is AC coupled: its frame mean is the A zero, whatever the 3V3 rail does.
	// With amplitude 0 there is no signal to average, use the stored zero then.
	float za = Mean(f.a);
	if (f.amp == 0 && cal.zeroValid(f.range)) za = cal.zeroA[f.range];
	float off;
	float zb = cal.offsetB(f.range, off) ? za + off : Mean(f.b);
	float rs = (f.range >= 1 && f.range <= 3) ? cal.rs[f.range] : 0;
	c.v.resize(n);
	c.i.resize(n);
	c.va.resize(n);
	for (size_t k = 0; k < n; k++) {
		float va = (za - f.a[k]) * cal.scalerGain / 1000.0f;
		float vb = (zb - f.b[k]) * cal.scalerGain / 1000.0f * cal.kB;
		c.va[k]  = va;
		c.v[k]   = vb;
		c.i[k]   = rs > 0 ? (va - vb) / rs * 1000.0f : 0.0f;
	}
	return c;
}

static void SmoothArr(std::vector<float> &v, const float *w, int half, float norm) {
	size_t n = v.size();
	if (n < (size_t)(2 * half + 1)) return;
	std::vector<float> o(n);
	for (size_t k = 0; k < n; k++) {
		float s = 0;
		for (int j = -half; j <= half; j++) s += w[j + half] * v[(k + n + j) % n];
		o[k] = s / norm;
	}
	v.swap(o);
}

void Smooth(Curve &c, int level) {
	if (level <= 0 || c.v.empty()) return;
	static const float w5[] = {-3, 12, 17, 12, -3};                  // /35
	static const float w9[] = {-21, 14, 39, 54, 59, 54, 39, 14, -21}; // /231
	const float *w = level >= 2 ? w9 : w5;
	int half       = level >= 2 ? 4 : 2;
	float norm     = level >= 2 ? 231.0f : 35.0f;
	SmoothArr(c.v, w, half, norm);
	SmoothArr(c.i, w, half, norm);
	SmoothArr(c.va, w, half, norm);
}

bool Blend(Curve &avg, const Curve &now, float weight, const Calibration &cal) {
	bool restart = avg.empty() || avg.range != now.range || avg.amp != now.amp || avg.v.size() != now.v.size();
	if (!restart) {
		float d = Distance(avg, now, cal);
		restart = d < 0 || d > 8.0f; // probe moved / load changed: follow at once
	}
	if (restart) {
		avg = now;
		return true;
	}
	for (size_t k = 0; k < now.v.size(); k++) {
		avg.v[k] += (now.v[k] - avg.v[k]) * weight;
		avg.i[k] += (now.i[k] - avg.i[k]) * weight;
		avg.va[k] += (now.va[k] - avg.va[k]) * weight;
	}
	avg.freq = now.freq;
	return false;
}

CurveFeatures Analyse(const Curve &c, const Calibration &cal) {
	CurveFeatures F;
	if (c.empty() || c.range < 1 || c.range > 3) return F;
	float rs  = cal.rs[c.range];
	float vpk = c.VPeak();
	if (vpk < 0.05f) return F;
	float ish = vpk / rs * 1000.0f; // mA
	size_t n  = c.v.size();

	std::vector<float> x(n), u(n);
	for (size_t k = 0; k < n; k++) {
		x[k] = c.v[k] / vpk;
		u[k] = c.i[k] / ish;
	}
	for (size_t k = 0; k < n; k++) {
		F.xr = std::max(F.xr, std::fabs(x[k]));
		F.ur = std::max(F.ur, std::fabs(u[k]));
	}

	// loop area (shoelace) relative to an axis-aligned ellipse with the same spans
	double a2 = 0;
	for (size_t k = 0; k < n; k++) {
		size_t j = (k + 1) % n;
		a2 += x[k] * u[j] - x[j] * u[k];
	}
	float ell = kPi * std::max(F.xr, 1e-4f) * std::max(F.ur, 1e-4f);
	F.area    = (float)std::fabs(a2 / 2.0) / ell;

	// straight fit through the origin and per-half conductances
	double sxu = 0, sxx = 0, pxu = 0, pxx = 0, nxu = 0, nxx = 0;
	for (size_t k = 0; k < n; k++) {
		sxu += x[k] * u[k];
		sxx += x[k] * x[k];
		if (x[k] > 0) {
			pxu += x[k] * u[k];
			pxx += x[k] * x[k];
		} else {
			nxu += x[k] * u[k];
			nxx += x[k] * x[k];
		}
	}
	float g  = sxx > 1e-9 ? (float)(sxu / sxx) : 0;
	double e = 0;
	for (size_t k = 0; k < n; k++) e += (u[k] - g * x[k]) * (u[k] - g * x[k]);
	F.resid  = (float)std::sqrt(e / n) / std::max(F.ur, 1e-4f);
	float gp = pxx > 1e-9 ? (float)(pxu / pxx) : 0;
	float gn = nxx > 1e-9 ? (float)(nxu / nxx) : 0;
	// a half where the probe voltage hardly moves is "clamped": treat it as high conductance
	float xp = 0, xn = 0;
	for (size_t k = 0; k < n; k++) {
		xp = std::max(xp, x[k]);
		xn = std::max(xn, -x[k]);
	}
	F.asym = std::fabs(xp - xn) / std::max(xp + xn, 1e-4f);
	if (std::fabs(gp) + std::fabs(gn) > 1e-6f) F.asym = std::max(F.asym, std::fabs(gp - gn) / (std::fabs(gp) + std::fabs(gn)));

	// knees: least |V| at which the current exceeds 10 % of the short current
	float thr = 0.1f;
	F.kneeNeg = 0;
	F.kneePos = 0;
	bool hasNeg = false, hasPos = false;
	for (size_t k = 0; k < n; k++) {
		if (u[k] < -thr && x[k] < 0) {
			if (!hasNeg || c.v[k] > F.kneeNeg) F.kneeNeg = c.v[k];
			hasNeg = true;
		}
		if (u[k] > thr && x[k] > 0) {
			if (!hasPos || c.v[k] < F.kneePos) F.kneePos = c.v[k];
			hasPos = true;
		}
	}

	F.score = std::min(F.xr, F.ur);
	char buf[160];
	if (F.ur < 0.05f) {
		F.cls = kClassOpen;
		snprintf(buf, sizeof(buf), T("open, > %s"), FormatOhms(rs * 20).c_str());
	} else if (F.xr < 0.05f) {
		F.cls = kClassShort;
		float r = F.xr / std::max(F.ur, 1e-4f) * rs;
		snprintf(buf, sizeof(buf), T("short / low-Z, ~%s or big C"), FormatOhms(r).c_str());
	} else if (F.area > 0.55f && F.asym < 0.3f) {
		F.cls = kClassCapacitive;
		float vbpk = F.xr * vpk;
		float ipk  = F.ur * ish / 1000.0f;
		if (c.freq > 1) F.c = ipk / (2.0f * kPi * c.freq * vbpk);
		snprintf(buf, sizeof(buf), T("capacitive, ~%s"), FormatFarads(F.c).c_str());
	} else if (F.asym > 0.35f && F.resid > 0.08f) {
		F.cls = F.area > 0.25f ? kClassDiodeCap : kClassDiode;
		float knee = (std::fabs(F.kneeNeg) > 0 && (std::fabs(F.kneeNeg) < std::fabs(F.kneePos) || F.kneePos == 0)) ? F.kneeNeg : F.kneePos;
		snprintf(buf, sizeof(buf), T("%s, knee %+.2f V"), F.cls == kClassDiode ? T("diode") : T("diode + C"), knee);
	} else if (F.resid < 0.07f && F.area < 0.2f) {
		F.cls = kClassResistive;
		F.r   = g > 1e-6f ? rs / g : 1e12f;
		snprintf(buf, sizeof(buf), T("resistive, ~%s"), FormatOhms(F.r).c_str());
	} else if (F.area > 0.2f && F.resid < 0.15f && F.asym < 0.3f) {
		F.cls = kClassRC;
		snprintf(buf, sizeof(buf), "%s", T("R + C"));
	} else {
		F.cls = kClassNonlinear;
		snprintf(buf, sizeof(buf), T("semiconductor, knees %+.2f / %+.2f V"), F.kneeNeg, F.kneePos);
	}
	F.summary = buf;
	return F;
}

float Distance(const Curve &a, const Curve &b, const Calibration &cal) {
	if (a.empty() || b.empty() || a.range != b.range || a.range < 1 || a.range > 3) return -1;
	if (a.v.size() != b.v.size()) return -1;
	float vpa = a.VPeak(), vpb = b.VPeak();
	if (vpa < 0.05f || vpb < 0.05f || std::fabs(vpa - vpb) / std::max(vpa, vpb) > 0.15f) return -1;
	float vpk = 0.5f * (vpa + vpb);
	float ish = vpk / cal.rs[a.range] * 1000.0f;
	double s  = 0;
	for (size_t k = 0; k < a.v.size(); k++) {
		float dv = (a.v[k] - b.v[k]) / vpk;
		float di = (a.i[k] - b.i[k]) / ish;
		s += std::sqrt(dv * dv + di * di);
	}
	return (float)(s / a.v.size() * 100.0);
}

static float Median(std::vector<float> &v) {
	if (v.empty()) return 0;
	size_t m = v.size() / 2;
	std::nth_element(v.begin(), v.begin() + m, v.end());
	float hi = v[m];
	if (v.size() % 2) return hi;
	float lo = *std::max_element(v.begin(), v.begin() + m);
	return 0.5f * (lo + hi);
}

Curve MedianCurve(const std::vector<const Curve *> &curves) {
	Curve out;
	if (curves.empty()) return out;
	const Curve &f = *curves[0];
	out.range = f.range;
	out.amp   = f.amp;
	out.freq  = f.freq;
	size_t n  = f.v.size();
	out.v.resize(n);
	out.i.resize(n);
	out.va.resize(n);
	std::vector<float> tv, ti, ta;
	for (size_t k = 0; k < n; k++) {
		tv.clear();
		ti.clear();
		ta.clear();
		for (auto c : curves) {
			if (c->v.size() != n) continue;
			tv.push_back(c->v[k]);
			ti.push_back(c->i[k]);
			ta.push_back(c->va[k]);
		}
		out.v[k]  = Median(tv);
		out.i[k]  = Median(ti);
		out.va[k] = Median(ta);
	}
	return out;
}

std::string FormatOhms(float r) {
	char buf[32];
	if (r >= 1e6f)
		snprintf(buf, sizeof(buf), "%.3g %s", r / 1e6f, T("MOhm"));
	else if (r >= 1e3f)
		snprintf(buf, sizeof(buf), "%.3g %s", r / 1e3f, T("kOhm"));
	else
		snprintf(buf, sizeof(buf), "%.3g %s", r, T("Ohm"));
	return buf;
}

std::string FormatFarads(float c) {
	char buf[32];
	if (c >= 1e-6f)
		snprintf(buf, sizeof(buf), "%.3g %s", c * 1e6f, T("uF"));
	else if (c >= 1e-9f)
		snprintf(buf, sizeof(buf), "%.3g %s", c * 1e9f, T("nF"));
	else
		snprintf(buf, sizeof(buf), "%.3g %s", c * 1e12f, T("pF"));
	return buf;
}

} // namespace Tester
