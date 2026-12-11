#pragma once

// "V-I Tester" window: connects to the ESP32 tester, shows the live curve, walks through the nets
// of the loaded board telling where to put the probe, stores the curves and reports suspicious nets.

#include "NetAnalysis.h"
#include "ProbeSession.h"
#include "ViCurve.h"
#include "ViDevice.h"

#include "imgui/imgui.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class Confparse;
class Board;
struct Pin;

namespace Tester {

// What the panel needs from the board view.
struct TesterHost {
	std::function<void(std::shared_ptr<Pin>)> focusPin; // centre the view on a pin, select its net, flip side if needed
	std::function<std::shared_ptr<Pin>()> selectedPin;   // pin the user clicked, or nullptr
	std::function<ImVec2(float, float)> coordToScreen;  // board coordinates -> screen
	std::function<std::string()> selectedPart;          // name of the part last clicked on the board, or ""
	std::function<int()> currentSide;                   // 0 top, 1 bottom
	std::function<bool(const char *)> isPressed;        // key binding by name
	std::function<void(int)> setLanguage;               // whole program
	std::function<bool()> isDark;
	std::function<void(bool)> setTheme;
	ImVec2 panelMin, panelMax;                          // tester window rectangle (to keep the probe point visible)
};

class TesterPanel {
  public:
	explicit TesterPanel(Confparse &conf);
	~TesterPanel();

	void OnBoardLoaded(Board *board, const std::string &boardPath);
	void OnLanguageChanged(); // rebuild texts made in the old language
	void Draw(bool *open, TesterHost &host);
	void DrawBoardOverlay(ImDrawList *draw, TesterHost &host);
	bool WantsFrames() const; // keep the main loop awake (live curve)
	// drawing the area rectangle: the board view hands over the left mouse button (board coordinates)
	bool WantsBoardMouse() const { return drawingRect_; }
	void BoardMouse(float x, float y, bool clicked, bool down);

  private:
	enum OpKind { kOpRecord, kOpZero, kOpOpen };
	struct Op {
		int ticket;
		OpKind kind;
		int range;
	};
	enum Order { kOrderBoard, kOrderName };
	enum ScopeMode { kScopeAll = 0, kScopeAreas, kScopePart, kScopeRect };

	void LoadConfig();
	void SaveCalibration();
	void SetLang(int lang);
	void ApplyDenoise();

	void DrawHeader(TesterHost &host);
	void DrawInstruction(TesterHost &host);
	void DrawPlot(float size);
	void DrawNetInfo(TesterHost &host);
	void DrawNets(TesterHost &host);
	void DrawReport(TesterHost &host);
	void DrawSettings(TesterHost &host);
	void DrawCalibrationPopup();
	void DrawScope(TesterHost &host);
	void ComputeScope();
	bool InScope(int node) const { return node >= 0 && node < (int)inScope_.size() && inScope_[node]; }
	bool InScope(const std::string &net) const { return InScope(analysis_.NodeIndexOfNet(net)); }
	std::string ScopeSummary() const;
	void SaveScope();
	void FinishRect();

	void PollDevice(TesterHost &host);
	void AutoRange();
	void AutoRecord();
	void BuildWalk();
	void SetTarget(int node, TesterHost &host, std::shared_ptr<Pin> pin = nullptr);
	void Advance(int dir, bool unmeasuredOnly, TesterHost &host);
	void Record();
	void StartCalibration();
	void Autosave();
	void RunAnalysis();
	void UpdateSimLoad();
	int NodeSeverity(const std::string &node);
	std::shared_ptr<Pin> ProbePinFor(int node, int side);
	std::shared_ptr<Pin> FindPin(const std::string &where);
	bool Connected() const { return dev_.GetState() == ViDevice::kConnected; }

	Confparse &conf_;
	ViDevice dev_;
	Calibration cal_;
	std::vector<std::string> ports_;
	std::string portSel_ = "AUTO"; // AUTO, SIM or a port name
	bool autoConnectTried_ = false;

	Board *board_ = nullptr;
	std::string boardPath_, sessionPath_, refPath_;
	BoardAnalysis analysis_;
	ProbeSession session_, reference_;
	bool haveRef_ = false;
	AnalysisSettings aset_;
	std::vector<Finding> findings_;
	bool findingsStale_ = true;

	std::vector<int> walk_; // node indices in probing order
	int walkPos_ = -1;
	int target_  = -1; // node index
	std::shared_ptr<Pin> targetPin_;
	bool followSelection_ = true;
	std::shared_ptr<Pin> lastSelected_;
	bool skipNoPrediction_ = false;
	bool skipHidden_       = true; // nets whose only points are under a package (BGA balls)
	bool onlySemi_         = false;
	Order order_           = kOrderBoard;
	bool autoAdvance_      = true;

	// area to check
	int scopeMode_          = kScopeAll;
	uint32_t scopeAreas_    = 0;    // bit (1 << Area)
	std::string scopePart_;         // refdes
	char partBuf_[48]       = {0};
	bool scopeNeighbours_   = true; // part mode: plus the nets one passive away
	bool scopePartFound_    = false;
	ImVec2 partCentre_      = ImVec2(0, 0);
	float partRadius_       = 0;
	bool rectValid_         = false;
	ImVec2 rectA_, rectB_;          // board coordinates
	bool drawingRect_       = false, rectDragging_ = false;
	bool reportInScope_     = true;
	std::vector<char> inScope_;     // per node
	std::map<int, std::vector<std::shared_ptr<Pin>>> scopePins_; // probe points inside the area, best first
	bool scopeLoaded_       = false;

	// measuring
	bool autoRange_  = true; // live view picks the range
	bool allRanges_  = true; // record every range
	bool autoRecord_ = false;
	int denoise_     = 1; // 0 off, 1 normal, 2 strong
	Curve liveAvg_;
	int recordPeriods_ = 16;
	std::vector<Op> ops_;
	std::map<int, RawFrame> opFrames_;
	bool recordBatch_ = false, calBatch_ = false;
	int calTotal_     = 0;
	std::string calResult_;
	bool openCalPopup_ = false;

	RawFrame liveRaw_;
	Curve live_, prevLive_;
	uint64_t liveSeq_  = 0;
	int rangeVote_     = 0;
	int stableFrames_  = 0;
	bool armed_        = true; // auto-record waits for the probe to be lifted between nets
	int skipFrames_    = 0;
	bool justRecorded_ = false;
	double flashUntil_ = 0;

	std::string msg_;
	int simMode_ = 0; // 0 = auto from net
	char filter_[64] = {0};
	ImVec2 lastDisplay_ = ImVec2(0, 0);
};

} // namespace Tester
