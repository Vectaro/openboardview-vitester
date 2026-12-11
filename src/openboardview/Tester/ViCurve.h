#pragma once

// V-I curve maths: raw ADC frames -> volts/milliamps, curve classification, curve distance.
// Hardware model (see firmware/vi_tester/vi_tester.ino):
//   Vadc = zero - 0.1 * V   (both scalers inverted, 100k/10k)
//   node A = driver output, node B = probe, Rs between them, I = (VA - VB) / Rs

#include <cstdint>
#include <string>
#include <vector>

namespace Tester {

static const int kPoints = 64;

struct RawFrame {
	std::vector<float> a, b; // ADC pin voltage, mV, kPoints each
	int range    = 0;        // 0 = off, 1..3 = K1..K3
	int amp      = 0;        // DAC amplitude code 0..127
	int periods  = 0;
	int overruns = 0;
	float freq   = 0;        // measured by the firmware, Hz
	uint64_t seq = 0;
};

// The A channel zero is taken from every frame (the driver is AC coupled, so VA averages to 0).
// B is read relative to it: zeroB - zeroA is calibrated per range, because switching a relay
// loads the ESP32 3V3 rail that also makes the scaler reference voltages.
struct Calibration {
	float zeroA[4] = {0, 0, 0, 0}; // ADC mV at V = 0, per range (0 = not calibrated)
	float zeroB[4] = {0, 0, 0, 0};
	float kB    = 1.0f;         // B gain correction relative to A (open-probe calibration)
	float rs[4] = {0, 970.0f, 9910.0f, 100000.0f};
	float scalerGain = 10.0f;   // V_node = (zero - Vadc) * gain / 1000

	bool zeroValid(int r) const { return r >= 0 && r < 4 && zeroA[r] > 0 && zeroB[r] > 0; }
	bool allZeroValid() const { return zeroValid(1) && zeroValid(2) && zeroValid(3); }
	bool openValid() const { return kB != 1.0f; }
	// zeroB - zeroA for a range, falling back to any calibrated range
	bool offsetB(int r, float &off) const;
};

enum CurveClass {
	kClassNone = 0,
	kClassOpen,       // no current
	kClassShort,      // no voltage (short or very big capacitance)
	kClassResistive,  // straight sloped line
	kClassCapacitive, // ellipse
	kClassRC,         // tilted ellipse (R and C together)
	kClassDiode,      // one-sided knee
	kClassDiodeCap,   // one-sided knee with a loop
	kClassNonlinear,  // symmetric knees / other semiconductor
	kClassCount
};

const char *ClassName(CurveClass c);
const char *ClassShortName(CurveClass c);

struct Curve {
	std::vector<float> v; // probe (node B) voltage, V
	std::vector<float> i; // current into the probe, mA
	std::vector<float> va; // driver (node A) voltage, V
	int range  = 0;
	int amp    = 0;
	float freq = 0;
	bool empty() const { return v.empty(); }
	float VPeak() const;      // max |VA|
	float IShort(float rs) const; // current a dead short would draw, mA
};

Curve ToCurve(const RawFrame &f, const Calibration &cal);

// Noise reduction along one period (the curve is periodic): Savitzky-Golay, quadratic.
// level 0 = off, 1 = 5-point, 2 = 9-point. Keeps diode knees, removes ADC fuzz.
void Smooth(Curve &c, int level);
// Running average of live frames: blends `now` into `avg` unless the curve changed a lot
// (probe moved), then starts over. Returns true if it started over.
bool Blend(Curve &avg, const Curve &now, float weight, const Calibration &cal);

struct CurveFeatures {
	CurveClass cls = kClassNone;
	float xr = 0, ur = 0;    // normalised voltage / current spans (0..1)
	float area = 0;          // loop area / ellipse of same span (0 line, 1 pure C)
	float resid = 0;         // nonlinearity of a straight fit
	float asym = 0;          // conductance difference between + and - halves
	float r = 0;             // ohms, for resistive
	float c = 0;             // farads, for capacitive
	float kneeNeg = 0, kneePos = 0; // V where the current reaches 10 % of the short current
	float score = 0;         // how much the curve shows on this range: min(voltage, current) span
	std::string summary;
};

CurveFeatures Analyse(const Curve &c, const Calibration &cal);

// Distance between two curves taken on the same range, in % of the short-circuit current/voltage span.
// Returns -1 if the curves are not comparable (range / amplitude differ).
float Distance(const Curve &a, const Curve &b, const Calibration &cal);

// Point-by-point median of several curves (all the same range/amp).
Curve MedianCurve(const std::vector<const Curve *> &curves);

std::string FormatOhms(float r);
std::string FormatFarads(float c);

} // namespace Tester
