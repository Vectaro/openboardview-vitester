#include "TesterPanel.h"
#include "Lang.h"

#include "../Board.h"
#include "../confparse.h"
#include "../platform.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <functional>
#include <fstream>

namespace Tester {

static const int kAmpSteps[]      = {16, 32, 64, 127};
static const char *kAmpVolts[]    = {"±0.9 V", "±1.8 V", "±3.5 V", "±7.4 V"};
static const int kFreqs[]         = {50, 100};
static const char *kRangeLabels[] = {"Off", "1k", "10k", "100k"};

static const ImU32 kColLive  = IM_COL32(255, 210, 40, 255);
static const ImU32 kColStore = IM_COL32(80, 220, 110, 255);
static const ImU32 kColRef   = IM_COL32(90, 160, 255, 220);
static const ImU32 kColSev[] = {IM_COL32(150, 150, 150, 255), IM_COL32(220, 200, 60, 255), IM_COL32(255, 150, 40, 255), IM_COL32(255, 60, 60, 255)};
// soft status colours; the accent follows the theme so it stays readable on light backgrounds
static ImVec4 kGood(0.45f, 0.80f, 0.56f, 1), kWarn(0.96f, 0.66f, 0.32f, 1), kBad(0.93f, 0.42f, 0.42f, 1), kDim(0.55f, 0.58f, 0.62f, 1),
    kAccent(0.98f, 0.80f, 0.36f, 1);

static void ThemeColours(bool dark) {
	kAccent = dark ? ImVec4(0.98f, 0.80f, 0.36f, 1) : ImVec4(0.80f, 0.47f, 0.05f, 1);
	kGood   = dark ? ImVec4(0.45f, 0.80f, 0.56f, 1) : ImVec4(0.20f, 0.60f, 0.35f, 1);
}

static bool FileExists(const std::string &p) {
	std::ifstream f(p.c_str());
	return (bool)f;
}

static std::string PinWhere(const Pin &p) {
	std::string c = p.component ? p.component->name : "?";
	return c + "." + p.number;
}

static std::string PinLabel(const Pin &p) {
	if (p.type == Pin::kPinTypeTestPad || !p.component || p.component->is_dummy()) return std::string(T("test pad")) + " " + p.number;
	if (p.component->pins.size() == 1 || p.number.empty()) return p.component->name;
	std::string s = p.component->name + " " + T("pin") + " " + p.number;
	if (!p.name.empty() && p.name != p.number) s += " (" + p.name + ")";
	return s;
}

static const char *SideName(const Pin &p) {
	return p.board_side == kBoardSideTop ? T("top side") : p.board_side == kBoardSideBottom ? T("bottom side") : T("both sides");
}

static bool BigButton(const char *label, ImVec4 col, ImVec2 size) {
	ImGui::PushStyleColor(ImGuiCol_Button, col);
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(std::min(1.0f, col.x * 1.15f), std::min(1.0f, col.y * 1.15f), std::min(1.0f, col.z * 1.15f), 1));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(col.x * 0.85f, col.y * 0.85f, col.z * 0.85f, 1));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.08f, 0.09f, 0.10f, 1));
	bool r = ImGui::Button(label, size);
	ImGui::PopStyleColor(4);
	return r;
}

// SameLine() only if the next button still fits on this line
static void SameLineIfFits(const char *label) {
	float need = ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2 + ImGui::GetStyle().ItemSpacing.x;
	float used = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;
	if (used + need < ImGui::GetWindowContentRegionMax().x) ImGui::SameLine();
}

static void Help(const char *text) {
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", text);
}

TesterPanel::TesterPanel(Confparse &conf) : conf_(conf) {
	ports_ = SerialPort::ListPorts();
}

TesterPanel::~TesterPanel() {
	dev_.Disconnect();
	if (session_.dirty) Autosave();
}

// ------------------------------------------------------------------ config

void TesterPanel::LoadConfig() {
	static bool loaded = false;
	if (loaded) return;
	loaded = true;
	SetLanguage(conf_.ParseInt("testerLang", SystemLanguage()));
	const char *za[] = {"", "testerZeroA1", "testerZeroA2", "testerZeroA3"};
	const char *zb[] = {"", "testerZeroB1", "testerZeroB2", "testerZeroB3"};
	for (int r = 1; r <= 3; r++) {
		cal_.zeroA[r] = (float)conf_.ParseDouble(za[r], 0);
		cal_.zeroB[r] = (float)conf_.ParseDouble(zb[r], 0);
	}
	cal_.kB    = (float)conf_.ParseDouble("testerKB", 1.0);
	cal_.rs[1] = (float)conf_.ParseDouble("testerRs1", 970.0);
	cal_.rs[2] = (float)conf_.ParseDouble("testerRs2", 9910.0);
	cal_.rs[3] = (float)conf_.ParseDouble("testerRs3", 100000.0);
	autoRange_  = conf_.ParseBool("testerAutoRange", true);
	allRanges_  = conf_.ParseBool("testerAllRanges", true);
	autoRecord_ = conf_.ParseBool("testerAutoRecord", false);
	denoise_    = std::max(0, std::min(2, conf_.ParseInt("testerDenoise", 1)));
	ApplyDenoise();
	dev_.SetRange(std::max(1, std::min(3, conf_.ParseInt("testerRange", 2))));
	dev_.SetAmp(conf_.ParseInt("testerAmp", 64));
	dev_.SetFreq(conf_.ParseInt("testerFreq", 100));
	skipHidden_      = conf_.ParseBool("testerSkipHidden", true);
	scopeMode_       = std::max(0, std::min(3, conf_.ParseInt("testerScopeMode", kScopeAll)));
	scopeAreas_      = (uint32_t)conf_.ParseInt("testerScopeAreas", 0);
	scopeNeighbours_ = conf_.ParseBool("testerScopeNeighbours", true);
	reportInScope_   = conf_.ParseBool("testerReportInScope", true);
	portSel_ = conf_.ParseStr("testerPort", "AUTO");
	if (portSel_.empty()) portSel_ = "AUTO";
	// keep the last used port in the list even if it is not plugged in right now
	if (portSel_ != "AUTO" && portSel_ != "SIM" && std::find(ports_.begin(), ports_.end(), portSel_) == ports_.end()) ports_.push_back(portSel_);
}

void TesterPanel::SaveCalibration() {
	const char *za[] = {"", "testerZeroA1", "testerZeroA2", "testerZeroA3"};
	const char *zb[] = {"", "testerZeroB1", "testerZeroB2", "testerZeroB3"};
	for (int r = 1; r <= 3; r++) {
		conf_.WriteFloat(za[r], cal_.zeroA[r]);
		conf_.WriteFloat(zb[r], cal_.zeroB[r]);
	}
	conf_.WriteFloat("testerKB", cal_.kB);
}

void TesterPanel::SetLang(int lang) {
	SetLanguage(lang);
	conf_.WriteInt("testerLang", lang);
	OnLanguageChanged(); // the "expected" texts are built in the current language
}

void TesterPanel::ApplyDenoise() {
	dev_.SetLivePeriods(denoise_ >= 2 ? 8 : 4); // more periods per frame = less noise, a bit slower
	liveAvg_ = Curve();
}

void TesterPanel::OnLanguageChanged() {
	if (board_) {
		analysis_.Build(board_);
		findingsStale_ = true;
	}
}

bool TesterPanel::WantsFrames() const {
	auto s = dev_.GetState();
	return s == ViDevice::kConnected || s == ViDevice::kConnecting || !ops_.empty();
}

// ------------------------------------------------------------------ board / session

void TesterPanel::OnBoardLoaded(Board *board, const std::string &boardPath) {
	LoadConfig();
	if (session_.dirty) Autosave();
	board_     = board;
	boardPath_ = boardPath;
	analysis_.Build(board);
	session_.Clear();
	reference_.Clear();
	haveRef_      = false;
	target_       = -1;
	targetPin_    = nullptr;
	lastSelected_ = nullptr;
	walkPos_      = -1;
	findings_.clear();
	findingsStale_     = true;
	msg_.clear();
	sessionPath_       = boardPath + ".vitest";
	session_.boardFile = boardPath;
	std::string err;
	char b[200];
	if (FileExists(sessionPath_)) {
		if (session_.Load(sessionPath_, err)) {
			snprintf(b, sizeof(b), T("loaded %d saved nets for this board"), (int)session_.meas.size());
			msg_ = b;
		} else
			msg_ = err;
	}
	if (conf_.ParseStr("testerScopeBoard", "") == boardPath) {
		scopePart_ = conf_.ParseStr("testerScopePart", "");
		rectA_     = ImVec2((float)conf_.ParseDouble("testerRectAx", 0), (float)conf_.ParseDouble("testerRectAy", 0));
		rectB_     = ImVec2((float)conf_.ParseDouble("testerRectBx", 0), (float)conf_.ParseDouble("testerRectBy", 0));
		rectValid_ = rectA_.x != rectB_.x && rectA_.y != rectB_.y;
	} else {
		scopePart_.clear();
		rectValid_ = false;
		if (scopeMode_ == kScopePart || scopeMode_ == kScopeRect) scopeMode_ = kScopeAll;
	}
	snprintf(partBuf_, sizeof(partBuf_), "%s", scopePart_.c_str());
	drawingRect_ = rectDragging_ = false;
	refPath_ = boardPath + ".good.vitest";
	if (FileExists(refPath_) && reference_.Load(refPath_, err)) {
		haveRef_ = true;
		snprintf(b, sizeof(b), T("good-board reference loaded (%d nets)"), (int)reference_.meas.size());
		msg_ += (msg_.empty() ? "" : "; ") + std::string(b);
	}
	BuildWalk();

	// VITESTER_REPORT=<file.vitest>: print the report for that session against this board (debugging)
	if (const char *rp = getenv("VITESTER_REPORT")) {
		ProbeSession s;
		std::string e;
		if (!s.Load(rp, e)) {
			fprintf(stderr, "[vitester] %s: %s\n", rp, e.c_str());
		} else {
			int known = 0;
			for (auto &kv : s.meas)
				if (analysis_.NodeOfNet(kv.first)) known++;
			auto f = AnalyseSession(analysis_, s, haveRef_ ? &reference_ : nullptr, cal_, aset_);
			fprintf(stderr, "[vitester] report: %d nets measured, %d on this board, %d findings\n", (int)s.meas.size(), known, (int)f.size());
			for (auto &x : f) {
				const NodeInfo *ni = analysis_.NodeOfNet(x.node);
				const Measurement *m = s.Get(x.node);
				std::string where = m ? m->where : "";
				fprintf(stderr, "[vitester] %d %-24s @%-12s %s\n", x.severity, x.node.c_str(), where.c_str(), x.what.c_str());
				(void)ni;
			}
		}
	}
}

void TesterPanel::Autosave() {
	if (sessionPath_.empty() || !session_.dirty) return;
	std::string err;
	if (!session_.Save(sessionPath_, err)) msg_ = err;
}

void TesterPanel::BuildWalk() {
	walk_.clear();
	ComputeScope();
	auto &nodes = analysis_.Nodes();
	float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
	for (size_t k = 0; k < nodes.size(); k++) {
		NodeInfo &n = nodes[k];
		if (n.isGround || n.nPins < 2 || n.probePins.empty()) continue;
		if (skipNoPrediction_ && n.expected == 0) continue;
		if (skipHidden_ && !n.probeScore.empty() && n.probeScore[0] < BoardAnalysis::kUnreachable) continue;
		if (onlySemi_ && n.nSemi == 0) continue;
		if (!InScope((int)k)) continue;
		walk_.push_back((int)k);
		auto it  = scopePins_.find((int)k);
		auto &p  = (it != scopePins_.end() && !it->second.empty()) ? it->second[0]->position : n.probePins[0]->position;
		minx    = std::min(minx, p.x);
		maxx    = std::max(maxx, p.x);
		miny    = std::min(miny, p.y);
		maxy    = std::max(maxy, p.y);
	}
	if (order_ == kOrderName) {
		std::sort(walk_.begin(), walk_.end(), [&](int a, int b) { return nodes[a].name < nodes[b].name; });
	} else {
		// snake over the board in horizontal bands, so the hand moves as little as possible
		float band = std::max((maxy - miny) / 10.0f, 1.0f);
		std::sort(walk_.begin(), walk_.end(), [&](int a, int b) {
			auto ia  = scopePins_.find(a), ib = scopePins_.find(b);
			auto &pa = ia != scopePins_.end() ? ia->second[0]->position : nodes[a].probePins[0]->position;
			auto &pb = ib != scopePins_.end() ? ib->second[0]->position : nodes[b].probePins[0]->position;
			int ba = (int)((pa.y - miny) / band), bb = (int)((pb.y - miny) / band);
			if (ba != bb) return ba < bb;
			return (ba % 2 == 0) ? pa.x < pb.x : pa.x > pb.x;
		});
	}
	walkPos_ = -1;
	for (size_t k = 0; k < walk_.size(); k++)
		if (walk_[k] == target_) walkPos_ = (int)k;
}

// ------------------------------------------------------------------ area to check

void TesterPanel::ComputeScope() {
	auto &nodes = analysis_.Nodes();
	inScope_.assign(nodes.size(), 0);
	scopePins_.clear();
	scopePartFound_ = false;
	if (!board_ || nodes.empty()) return;

	// candidate probe pins of a node that satisfy 'inside', best first
	auto collect = [&](int ni, const std::function<bool(const Pin &)> &inside) {
		std::vector<std::pair<float, std::shared_ptr<Pin>>> cand;
		for (Net *n : nodes[ni].nets)
			for (auto &pin : n->pins)
				if (inside(*pin)) cand.push_back(std::make_pair(analysis_.ProbeScore(*pin), pin));
		if (cand.empty()) return false;
		std::stable_sort(cand.begin(), cand.end(), [](const std::pair<float, std::shared_ptr<Pin>> &a, const std::pair<float, std::shared_ptr<Pin>> &b) {
			return a.first > b.first;
		});
		auto &v = scopePins_[ni];
		for (size_t k = 0; k < cand.size() && k < 8; k++) v.push_back(cand[k].second);
		return true;
	};

	switch (scopeMode_) {
		case kScopeAreas:
			for (size_t k = 0; k < nodes.size(); k++) inScope_[k] = (nodes[k].areas & scopeAreas_) != 0;
			break;

		case kScopePart: {
			std::string want = scopePart_;
			for (auto &ch : want) ch = (char)toupper((unsigned char)ch);
			Component *part = nullptr;
			for (auto &c : board_->Components()) {
				std::string nm = c->name;
				for (auto &ch : nm) ch = (char)toupper((unsigned char)ch);
				if (!want.empty() && nm == want) {
					part = c.get();
					break;
				}
			}
			if (!part || part->pins.empty()) break;
			scopePartFound_ = true;
			float minx = 1e30f, miny = 1e30f, maxx = -1e30f, maxy = -1e30f;
			for (auto &p : part->pins) {
				minx = std::min(minx, p->position.x);
				maxx = std::max(maxx, p->position.x);
				miny = std::min(miny, p->position.y);
				maxy = std::max(maxy, p->position.y);
			}
			partCentre_  = ImVec2((minx + maxx) / 2, (miny + maxy) / 2);
			float half   = std::sqrt((maxx - minx) * (maxx - minx) + (maxy - miny) * (maxy - miny)) / 2;
			partRadius_  = std::max(half * 1.5f, half + 200.0f); // board units (mils): the part plus a ring of passives around it
			std::vector<int> own;
			for (auto &p : part->pins) {
				if (!p->net) continue;
				int ni = analysis_.NodeIndexOfNet(p->net->name);
				if (ni < 0 || nodes[ni].isGround || inScope_[ni]) continue;
				inScope_[ni] = 1;
				own.push_back(ni);
			}
			if (scopeNeighbours_) {
				// one passive away: pull-ups, series resistors, filters, coupling caps
				for (int ni : own)
					for (Net *n : nodes[ni].nets)
						for (auto &pin : n->pins) {
							Component *c = pin->component.get();
							if (!c || c == part || c->pins.size() != 2) continue;
							PartKind k = KindOf(*c);
							if (k != kPartRes && k != kPartCap && k != kPartLink && k != kPartSemi) continue;
							auto &other = c->pins[0] == pin ? c->pins[1] : c->pins[0];
							if (!other->net) continue;
							int oi = analysis_.NodeIndexOfNet(other->net->name);
							if (oi >= 0 && !nodes[oi].isGround) inScope_[oi] = 1;
						}
			}
			float r2 = partRadius_ * partRadius_;
			for (size_t k = 0; k < nodes.size(); k++)
				if (inScope_[k])
					collect((int)k, [&](const Pin &p) {
						float dx = p.position.x - partCentre_.x, dy = p.position.y - partCentre_.y;
						return dx * dx + dy * dy <= r2;
					});
			break;
		}

		case kScopeRect: {
			if (!rectValid_) break;
			float x0 = std::min(rectA_.x, rectB_.x), x1 = std::max(rectA_.x, rectB_.x);
			float y0 = std::min(rectA_.y, rectB_.y), y1 = std::max(rectA_.y, rectB_.y);
			auto inside = [&](const Pin &p) { return p.position.x >= x0 && p.position.x <= x1 && p.position.y >= y0 && p.position.y <= y1; };
			for (size_t k = 0; k < nodes.size(); k++)
				if (!nodes[k].isGround && collect((int)k, inside)) inScope_[k] = 1;
			break;
		}

		default: std::fill(inScope_.begin(), inScope_.end(), 1); break;
	}
}

std::string TesterPanel::ScopeSummary() const {
	switch (scopeMode_) {
		case kScopeAreas: {
			std::string s;
			int n = 0;
			for (int k = 0; k < kAreaCount; k++)
				if (scopeAreas_ & (1u << k)) {
					if (n++) s += ", ";
					s += AreaName(k);
				}
			return n ? s : std::string(T("no block chosen"));
		}
		case kScopePart:
			if (scopePart_.empty()) return T("around a part (not chosen)");
			return std::string(T("around")) + " " + scopePart_ + (scopePartFound_ ? "" : std::string(" (") + T("not on this board") + ")");
		case kScopeRect: return rectValid_ ? T("rectangle on the board") : T("rectangle (not drawn yet)");
		default: return T("whole board");
	}
}

void TesterPanel::SaveScope() {
	conf_.WriteInt("testerScopeMode", scopeMode_);
	conf_.WriteInt("testerScopeAreas", (int)scopeAreas_);
	conf_.WriteBool("testerScopeNeighbours", scopeNeighbours_);
	conf_.WriteBool("testerReportInScope", reportInScope_);
	conf_.WriteStr("testerScopeBoard", boardPath_.c_str());
	conf_.WriteStr("testerScopePart", scopePart_.c_str());
	conf_.WriteFloat("testerRectAx", rectA_.x);
	conf_.WriteFloat("testerRectAy", rectA_.y);
	conf_.WriteFloat("testerRectBx", rectB_.x);
	conf_.WriteFloat("testerRectBy", rectB_.y);
}

void TesterPanel::BoardMouse(float x, float y, bool clicked, bool down) {
	if (!drawingRect_) return;
	if (clicked) {
		rectA_ = rectB_ = ImVec2(x, y);
		rectDragging_   = true;
	} else if (rectDragging_) {
		rectB_ = ImVec2(x, y);
		if (!down) FinishRect();
	}
}

void TesterPanel::FinishRect() {
	rectDragging_ = false;
	if (std::fabs(rectA_.x - rectB_.x) < 1 || std::fabs(rectA_.y - rectB_.y) < 1) return; // a click, keep waiting
	drawingRect_ = false;
	rectValid_   = true;
	scopeMode_   = kScopeRect;
	SaveScope();
	BuildWalk();
	findingsStale_ = true;
	char b[120];
	snprintf(b, sizeof(b), T("area: %d nets inside the rectangle"), (int)walk_.size());
	msg_ = b;
}

void TesterPanel::DrawScope(TesterHost &host) {
	auto &nodes = analysis_.Nodes();
	ImGui::TextUnformatted(T("What to check:"));
	ImGui::SameLine();
	std::string label = ScopeSummary();
	if (label.size() > 60) label = label.substr(0, 57) + "...";
	label += "  v###scopebtn";
	bool narrowed = scopeMode_ != kScopeAll;
	if (narrowed) ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
	if (ImGui::Button(label.c_str())) ImGui::OpenPopup("scope");
	if (narrowed) ImGui::PopStyleColor();
	// keep the popup on screen: it is wider than the space right of the button
	const float popW = 600;
	ImVec2 popPos(std::max(4.0f, std::min(ImGui::GetItemRectMin().x, ImGui::GetIO().DisplaySize.x - popW - 8)), ImGui::GetItemRectMax().y + 2);
	Help(T("Whole board if you do not know where the fault is. If you already suspect a block (CPU, RAM, GPU, power...), a part or a spot on the board, narrow it down here."));
	if (narrowed) {
		ImGui::SameLine();
		if (ImGui::SmallButton(TL("whole board", "scopeall").c_str())) {
			scopeMode_ = kScopeAll;
			SaveScope();
			BuildWalk();
			findingsStale_ = true;
		}
	}
	if (drawingRect_) {
		ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
		ImGui::TextWrapped("%s", T("Drag a rectangle over the board area with the left mouse button. Esc = cancel."));
		ImGui::PopStyleColor();
		if (ImGui::IsKeyPressed(ImGuiKey_Escape)) drawingRect_ = rectDragging_ = false;
	}

	ImGui::SetNextWindowPos(popPos, ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(popW, 0));
	if (!ImGui::BeginPopup("scope")) return;
	bool changed = false;
	int mode     = scopeMode_;

	if (ImGui::RadioButton(TL("Whole board", "scm0").c_str(), &mode, kScopeAll)) changed = true;
	ImGui::SameLine();
	ImGui::TextDisabled("%s", T("- if you do not know where the fault is"));

	if (ImGui::RadioButton(TL("Board blocks", "scm1").c_str(), &mode, kScopeAreas)) changed = true;
	ImGui::SameLine();
	ImGui::TextDisabled("%s", T("- found by net names"));
	if (mode == kScopeAreas) {
		ImGui::Indent();
		if (ImGui::BeginTable("areas", 2)) {
			for (int k = 0; k < kAreaCount; k++) {
				int cnt = analysis_.AreaCount(k);
				if (cnt == 0) continue;
				ImGui::TableNextColumn();
				bool on = (scopeAreas_ & (1u << k)) != 0;
				char lbl[128];
				snprintf(lbl, sizeof(lbl), "%s (%d)###area%d", AreaName(k), cnt, k);
				if (ImGui::Checkbox(lbl, &on)) {
					scopeAreas_ = on ? (scopeAreas_ | (1u << k)) : (scopeAreas_ & ~(1u << k));
					changed     = true;
				}
				Help(AreaHint(k));
			}
			ImGui::EndTable();
		}
		if (ImGui::SmallButton(TL("clear", "areanone").c_str())) {
			scopeAreas_ = 0;
			changed     = true;
		}
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", T("Nets with meaningless names (N123...) get the block of the chip or passive they hang on. A net can be in several blocks, e.g. the VRAM supply is in Video memory and in Power supplies."));
		ImGui::PopStyleColor();
		ImGui::Unindent();
	}

	if (ImGui::RadioButton(TL("Around a part", "scm2").c_str(), &mode, kScopePart)) changed = true;
	ImGui::SameLine();
	ImGui::TextDisabled("%s", T("- all nets of one chip"));
	if (mode == kScopePart) {
		ImGui::Indent();
		ImGui::SetNextItemWidth(120);
		if (ImGui::InputTextWithHint("##part", T("e.g. U22"), partBuf_, sizeof(partBuf_))) {
			scopePart_ = partBuf_;
			changed    = true;
		}
		std::string sel = host.selectedPart ? host.selectedPart() : "";
		ImGui::SameLine();
		ImGui::BeginDisabled(sel.empty());
		std::string useLbl = sel.empty() ? std::string(T("click a part on the board")) : std::string(T("use")) + " " + sel;
		if (ImGui::Button((useLbl + "###usesel").c_str())) {
			scopePart_ = sel;
			snprintf(partBuf_, sizeof(partBuf_), "%s", sel.c_str());
			changed = true;
		}
		ImGui::EndDisabled();
		if (ImGui::Checkbox(TL("plus the resistors, capacitors and coils next to it", "scnb").c_str(), &scopeNeighbours_)) changed = true;
		Help(T("Also probes the far side of every 2-pin part on the chip's nets: pull-ups, series resistors, filters, coupling caps."));
		if (!scopePart_.empty() && !scopePartFound_ && scopeMode_ == kScopePart) ImGui::TextColored(kWarn, "%s", T("No such part on this board."));
		ImGui::Unindent();
	}

	if (ImGui::RadioButton(TL("Rectangle on the board", "scm3").c_str(), &mode, kScopeRect)) {
		changed = true;
		if (!rectValid_) {
			// nothing to show yet: go straight to drawing
			drawingRect_  = true;
			rectDragging_ = false;
			ImGui::CloseCurrentPopup();
		}
	}
	ImGui::SameLine();
	ImGui::TextDisabled("%s", T("- every net with a pin inside"));
	if (mode == kScopeRect) {
		ImGui::Indent();
		if (ImGui::Button(TL(rectValid_ ? "Draw again" : "Draw on the board", "drawrect").c_str())) {
			drawingRect_  = true;
			rectDragging_ = false;
			if (mode != scopeMode_) changed = true;
			ImGui::CloseCurrentPopup();
		}
		Help(T("Then drag over the board with the left mouse button. Zoom first if the area is small."));
		ImGui::Unindent();
	}

	if (mode != scopeMode_) scopeMode_ = mode;
	ImGui::Separator();
	if (ImGui::Checkbox(TL("Report: only this area", "repscope").c_str(), &reportInScope_)) {
		SaveScope();
		findingsStale_ = true;
	}
	if (changed) {
		SaveScope();
		BuildWalk();
		findingsStale_ = true;
	}
	int done = 0;
	for (int k : walk_)
		if (session_.Get(nodes[k].name)) done++;
	ImGui::Text(T("%d nets to probe, %d already measured"), (int)walk_.size(), done);
	if (ImGui::Button(TL("Start from the first one", "scopego").c_str()) && !walk_.empty()) {
		walkPos_ = -1;
		Advance(+1, true, host);
		ImGui::CloseCurrentPopup();
	}
	ImGui::SameLine();
	if (ImGui::Button(TL("Close", "scopeclose").c_str())) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
}

std::shared_ptr<Pin> TesterPanel::ProbePinFor(int node, int side) {
	auto &nodes = analysis_.Nodes();
	if (node < 0 || node >= (int)nodes.size() || nodes[node].probePins.empty()) return nullptr;
	// the side facing up is worth a bit, but never a worse kind of point (a BGA ball on top
	// instead of a capacitor underneath)
	auto pick = [&](const std::vector<std::shared_ptr<Pin>> &pins) {
		std::shared_ptr<Pin> best;
		float bs = -1;
		for (auto &p : pins) {
			float s = analysis_.ProbeScore(*p);
			if (s >= BoardAnalysis::kUnreachable && (p->board_side == kBoardSideBoth || (int)p->board_side == side)) s += 25;
			if (s > bs) {
				bs   = s;
				best = p;
			}
		}
		return best;
	};
	// inside the chosen area first, so the hand stays there
	auto it = scopePins_.find(node);
	if (it != scopePins_.end() && !it->second.empty()) {
		auto p = pick(it->second);
		if (p && analysis_.ProbeScore(*p) >= BoardAnalysis::kUnreachable) return p;
	}
	return pick(nodes[node].probePins);
}

std::shared_ptr<Pin> TesterPanel::FindPin(const std::string &where) {
	if (!board_) return nullptr;
	size_t dot = where.rfind('.');
	if (dot == std::string::npos) return nullptr;
	std::string comp = where.substr(0, dot), num = where.substr(dot + 1);
	for (auto &p : board_->Pins())
		if (p->number == num && p->component && p->component->name == comp) return p;
	return nullptr;
}

void TesterPanel::SetTarget(int node, TesterHost &host, std::shared_ptr<Pin> pin) {
	target_    = node;
	targetPin_ = pin ? pin : ProbePinFor(node, host.currentSide ? host.currentSide() : 0);
	walkPos_   = -1;
	for (size_t k = 0; k < walk_.size(); k++)
		if (walk_[k] == node) walkPos_ = (int)k;
	if (targetPin_ && host.focusPin) host.focusPin(targetPin_);
	lastSelected_ = host.selectedPin ? host.selectedPin() : nullptr;
	armed_        = false; // auto-record: wait until the probe is lifted from the previous point
	stableFrames_ = 0;
	UpdateSimLoad();
}

void TesterPanel::Advance(int dir, bool unmeasuredOnly, TesterHost &host) {
	if (walk_.empty()) return;
	auto &nodes = analysis_.Nodes();
	int n       = (int)walk_.size();
	int pos     = walkPos_;
	for (int step = 0; step < n; step++) {
		pos += dir;
		if (pos < 0 || pos >= n) {
			if (!unmeasuredOnly) return;
			pos = dir > 0 ? 0 : n - 1; // wrap when looking for unmeasured nets
		}
		if (!unmeasuredOnly || !session_.Get(nodes[walk_[pos]].name)) {
			SetTarget(walk_[pos], host);
			return;
		}
	}
	char b[128];
	snprintf(b, sizeof(b), T("all %d nets in the list are measured"), n);
	msg_ = b;
}

// ------------------------------------------------------------------ measuring

void TesterPanel::Record() {
	if (!Connected()) {
		msg_ = T("the tester is not connected");
		return;
	}
	if (target_ < 0) {
		msg_ = T("no target net: click a pin on the board or press Start");
		return;
	}
	if (!ops_.empty()) return;
	opFrames_.clear();
	recordBatch_ = true;
	if (allRanges_) {
		for (int r = 1; r <= 3; r++) ops_.push_back(Op{dev_.RequestCapture(recordPeriods_, -1, r), kOpRecord, r});
	} else {
		int r = std::max(1, dev_.Range());
		ops_.push_back(Op{dev_.RequestCapture(recordPeriods_, -1, r), kOpRecord, r});
	}
}

void TesterPanel::StartCalibration() {
	if (!Connected() || !ops_.empty()) return;
	opFrames_.clear();
	calBatch_ = true;
	calResult_.clear();
	// zero on every range (relay coils load the 3V3 rail that makes the references), then B gain on 1k
	for (int r = 1; r <= 3; r++) ops_.push_back(Op{dev_.RequestCapture(16, 0, r), kOpZero, r});
	ops_.push_back(Op{dev_.RequestCapture(16, -1, 1), kOpOpen, 1});
	calTotal_ = (int)ops_.size();
}

void TesterPanel::PollDevice(TesterHost &host) {
	(void)host;
	RawFrame fr;
	if (dev_.GetLive(fr, liveSeq_)) {
		liveSeq_ = fr.seq;
		if (skipFrames_ > 0)
			skipFrames_--; // first frame after a relay switch can carry the transient
		else {
			prevLive_ = live_;
			liveRaw_  = fr;
			live_     = ToCurve(fr, cal_);
			if (denoise_ > 0) {
				Smooth(live_, denoise_);
				Blend(liveAvg_, live_, denoise_ >= 2 ? 0.2f : 0.4f, cal_);
				live_ = liveAvg_;
			}
			if (ops_.empty()) {
				AutoRange();
				AutoRecord();
			}
		}
	}
	if (ops_.empty()) return;
	bool failed = false;
	for (auto it = ops_.begin(); it != ops_.end();) {
		if (!dev_.TakeResult(it->ticket, fr, failed)) {
			++it;
			continue;
		}
		if (failed) {
			msg_ = T("capture failed");
			ops_.clear();
			recordBatch_ = calBatch_ = false;
			return;
		}
		int key        = it->kind == kOpOpen ? 10 : it->range;
		opFrames_[key] = fr;
		it             = ops_.erase(it);
	}
	if (dev_.GetState() != ViDevice::kConnected) {
		ops_.clear();
		recordBatch_ = calBatch_ = false;
		return;
	}
	if (!ops_.empty()) return;

	// batch complete
	if (calBatch_) {
		calBatch_ = false;
		for (int r = 1; r <= 3; r++) {
			auto it = opFrames_.find(r);
			if (it == opFrames_.end() || it->second.a.empty()) continue;
			double sa = 0, sb = 0;
			for (size_t k = 0; k < it->second.a.size(); k++) {
				sa += it->second.a[k];
				sb += it->second.b[k];
			}
			cal_.zeroA[r] = (float)(sa / it->second.a.size());
			cal_.zeroB[r] = (float)(sb / it->second.b.size());
		}
		char b[200];
		auto it = opFrames_.find(10);
		if (it != opFrames_.end()) {
			Calibration c = cal_;
			c.kB          = 1.0f;
			Curve cv      = ToCurve(it->second, c);
			double num = 0, den = 0;
			for (size_t k = 0; k < cv.v.size(); k++) {
				num += cv.va[k] * cv.v[k];
				den += cv.v[k] * cv.v[k];
			}
			float kb = den > 1e-9 ? (float)(num / den) : 0;
			if (std::fabs(kb - 1.0f) > 0.15f) {
				snprintf(b, sizeof(b), T("B gain looks wrong (kB = %.3f): were the probes really touching nothing? Zero is saved, repeat to fix the gain."), kb);
				calResult_ = b;
			} else {
				cal_.kB = (std::fabs(kb - 1.0f) < 1e-4f) ? 1.0001f : kb;
				snprintf(b, sizeof(b), T("Done. Zero A %.0f / B %.0f mV, B gain %.3f."), cal_.zeroA[2], cal_.zeroB[2], cal_.kB);
				calResult_ = b;
			}
		}
		SaveCalibration();
		msg_ = calResult_;
		live_ = ToCurve(liveRaw_, cal_);
		return;
	}
	if (recordBatch_ && target_ >= 0) {
		recordBatch_ = false;
		Measurement m;
		m.node  = analysis_.Nodes()[target_].name;
		m.where = targetPin_ ? PinWhere(*targetPin_) : "";
		m.time  = (long long)time(nullptr);
		for (auto &kv : opFrames_)
			if (kv.first >= 1 && kv.first <= 3) {
				m.curves[kv.first] = ToCurve(kv.second, cal_);
				Smooth(m.curves[kv.first], denoise_);
			}
		if (m.curves.empty()) return;
		session_.meas[m.node] = m;
		session_.dirty        = true;
		findingsStale_        = true;
		Autosave();
		RunAnalysis();
		const Curve *best = m.Best(cal_);
		CurveFeatures F   = Analyse(*best, cal_);
		msg_              = std::string(T("recorded")) + " " + m.node + ": " + F.summary;
		int sev           = NodeSeverity(m.node);
		if (sev >= 2) msg_ += std::string("  <-- ") + (sev >= 3 ? T("FAULT") : T("SUSPICIOUS"));
		const NodeInfo *ni = analysis_.NodeOfNet(m.node);
		if (F.cls == kClassOpen && ni && !ni->Accepts(kClassOpen))
			msg_ += std::string("  ") + T("(OPEN where something was expected: if the probe slipped, press Enter again)");
		flashUntil_   = ImGui::GetTime() + 0.6;
		justRecorded_ = true;
		armed_        = false;
		stableFrames_ = 0;
		skipFrames_   = 1;
	}
}

// Live view: pick the range whose Rs is closest to the impedance on the probe (log scale),
// so the curve neither lies flat (open) nor stands vertical (short).
void TesterPanel::AutoRange() {
	if (!autoRange_ || live_.empty() || live_.range < 1 || live_.range > 3) return;
	CurveFeatures F = Analyse(live_, cal_);
	float rs        = cal_.rs[live_.range];
	float z         = F.ur > 1e-3f ? F.xr / F.ur * rs : 1e9f; // rough |Z|
	z               = std::max(z, 1.0f);
	int best        = live_.range;
	float bestErr   = std::fabs(std::log(z / rs));
	for (int r = 1; r <= 3; r++) {
		float e = std::fabs(std::log(z / cal_.rs[r]));
		if (e + 0.7f < bestErr) { // clearly better (about 2x closer), avoids flapping between ranges
			best    = r;
			bestErr = e;
		}
	}
	if (best == live_.range) {
		rangeVote_ = 0;
		return;
	}
	if (++rangeVote_ >= 2) {
		dev_.SetRange(best);
		rangeVote_    = 0;
		skipFrames_   = 1;
		stableFrames_ = 0;
	}
}

// Hands-free mode: record when the probe sits still on a point, after it was lifted from the last one.
void TesterPanel::AutoRecord() {
	if (!autoRecord_ || target_ < 0 || live_.empty()) return;
	CurveFeatures F = Analyse(live_, cal_);
	if (F.cls == kClassOpen || F.cls == kClassNone) {
		armed_        = true; // probe in the air
		stableFrames_ = 0;
		return;
	}
	if (!armed_) return;
	float d = (prevLive_.range == live_.range) ? Distance(live_, prevLive_, cal_) : -1;
	if (d >= 0 && d < 3.0f)
		stableFrames_++;
	else
		stableFrames_ = 0;
	if (stableFrames_ >= 3) {
		stableFrames_ = 0;
		armed_        = false;
		Record();
	}
}

void TesterPanel::RunAnalysis() {
	findings_      = AnalyseSession(analysis_, session_, haveRef_ ? &reference_ : nullptr, cal_, aset_);
	findingsStale_ = false;
}

int TesterPanel::NodeSeverity(const std::string &node) {
	if (findingsStale_) RunAnalysis();
	int s = 0;
	for (auto &f : findings_)
		if (f.node == node) s = std::max(s, f.severity);
	return s;
}

void TesterPanel::UpdateSimLoad() {
	if (!dev_.IsSim()) return;
	SimLoad L;
	L.open      = false;
	int mode    = simMode_;
	auto &nodes = analysis_.Nodes();
	if (mode == 0 || mode == 9) {
		if (target_ < 0 || target_ >= (int)nodes.size()) {
			L.open = true;
		} else {
			NodeInfo &n = nodes[target_];
			unsigned h  = 2166136261u;
			for (char ch : n.name) h = (h ^ (unsigned char)ch) * 16777619u;
			if (n.isGround)
				L.shortGnd = true;
			else if (n.expected == (1u << kClassOpen))
				L.open = true;
			else {
				if (n.nSemi > 0) {
					L.diodeGnd  = true;
					L.diodeRail = true;
					L.railR     = 100.0f + (h % 5) * 2.0f;
				}
				if (n.nCap > 0) L.c = n.capTotal > 0 ? n.capTotal : (n.isRail ? 10e-6f * n.nCap : 100e-9f * n.nCap);
				if (n.resToGround) L.r = n.rGround > 0 ? n.rGround : 10000.0f;
				if (n.nSemi == 0 && n.nCap == 0 && n.nRes > 0 && !n.resToGround) L.open = true;
				if (h % 29 == 3) {
					L          = SimLoad();
					L.open     = false;
					L.shortGnd = !n.isRail;
					L.r        = n.isRail ? 2.0f : 0;
				} else if (h % 31 == 5 && n.nSemi > 0) {
					L.diodeRail = false;
					L.r         = 3300.0f;
				}
				if (mode == 9 && h % 7 == 1) { // extra damage: leaky pins and shorts
					if (n.nSemi > 0) {
						L.diodeRail = false;
						L.r         = 1500.0f;
					} else if (!n.isRail) {
						L          = SimLoad();
						L.open     = false;
						L.shortGnd = true;
					}
				}
			}
		}
	} else if (mode == 1)
		L.open = true;
	else if (mode == 2)
		L.shortGnd = true;
	else if (mode == 3)
		L.r = 4700.0f;
	else if (mode == 4)
		L.c = 100e-9f;
	else if (mode == 5)
		L.diodeGnd = true;
	else if (mode == 6) {
		L.diodeGnd  = true;
		L.diodeRail = true;
	} else if (mode == 7) {
		L.diodeGnd  = true;
		L.diodeRail = true;
		L.c         = 100e-9f;
	} else if (mode == 8)
		L.c = 10e-6f;
	dev_.SetSimLoad(L);
}

// ------------------------------------------------------------------ UI pieces

void TesterPanel::DrawHeader(TesterHost &host) {
	auto st        = dev_.GetState();
	bool connected = st == ViDevice::kConnected, busy = st == ViDevice::kConnecting;
	float h        = ImGui::GetFrameHeight();

	// step 1: tester
	if (connected) {
		ImGui::TextColored(kGood, "1 %s", T("Tester connected"));
		ImGui::SameLine();
		ImGui::TextDisabled("(%s)", dev_.Status().c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton(TL("Disconnect", "disc").c_str())) dev_.Disconnect();
	} else {
		ImGui::TextColored(busy ? kAccent : (st == ViDevice::kError ? kBad : kDim), "1 %s", busy ? T("Connecting...") : T("Tester"));
		ImGui::SameLine();
		std::string cur = portSel_ == "AUTO" ? T("Auto-detect port") : portSel_ == "SIM" ? T("Simulator (no hardware)") : portSel_;
		ImGui::SetNextItemWidth(190);
		ImGui::BeginDisabled(busy);
		if (ImGui::BeginCombo("##port", cur.c_str())) {
			if (ImGui::Selectable(T("Auto-detect port"), portSel_ == "AUTO")) portSel_ = "AUTO";
			for (auto &p : ports_)
				if (ImGui::Selectable(p.c_str(), portSel_ == p)) portSel_ = p;
			if (ImGui::Selectable(T("Simulator (no hardware)"), portSel_ == "SIM")) portSel_ = "SIM";
			ImGui::EndCombo();
		}
		if (ImGui::IsItemClicked()) ports_ = SerialPort::ListPorts();
		ImGui::SameLine();
		if (BigButton(TL("Connect", "conn").c_str(), kGood, ImVec2(0, h))) {
			conf_.WriteStr("testerPort", portSel_.c_str());
			dev_.Connect(portSel_);
			liveSeq_ = 0;
			live_    = Curve();
			UpdateSimLoad();
		}
		ImGui::EndDisabled();
		if (st == ViDevice::kError) ImGui::TextColored(kBad, "%s", dev_.Status().c_str());
	}

	// step 2: calibration
	bool calOk = cal_.allZeroValid() && cal_.openValid();
	ImGui::TextColored(calOk ? kGood : (connected ? kAccent : kDim), "2 %s", calOk ? T("Calibrated") : T("Calibration needed"));
	ImGui::SameLine();
	ImGui::BeginDisabled(!connected || !ops_.empty());
	if (ImGui::SmallButton(TL(calOk ? "Calibrate again" : "Calibrate", "cal").c_str())) openCalPopup_ = true;
	ImGui::EndDisabled();
	Help(T("Once after connecting, and whenever the curve looks shifted. Takes 2 seconds, probes must touch nothing."));

	// step 3: probing
	auto &nodes = analysis_.Nodes();
	int done    = 0;
	for (int k : walk_)
		if (session_.Get(nodes[k].name)) done++;
	if (board_) DrawScope(host);
	ImGui::TextColored(board_ ? (done == (int)walk_.size() && done > 0 ? kGood : kAccent) : kDim, "3 %s", T("Probing"));
	ImGui::SameLine();
	char prog[96];
	snprintf(prog, sizeof(prog), T("%d of %d nets"), done, (int)walk_.size());
	ImGui::ProgressBar(walk_.empty() ? 0.0f : (float)done / walk_.size(), ImVec2(-1, 0), board_ ? prog : T("open a boardview first"));

	if (connected && !calOk && ops_.empty() && !openCalPopup_ && !ImGui::IsPopupOpen("calib")) {
		static bool promptedOnce = false;
		if (!promptedOnce) {
			promptedOnce  = true;
			openCalPopup_ = true;
		}
	}
}

void TesterPanel::DrawCalibrationPopup() {
	if (openCalPopup_) {
		ImGui::OpenPopup("calib");
		openCalPopup_ = false;
		calResult_.clear();
	}
	ImGui::SetNextWindowSize(ImVec2(440, 0));
	if (!ImGui::BeginPopupModal("calib", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) return;
	ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.3f);
	ImGui::TextUnformatted(T("Calibration"));
	ImGui::PopFont();
	ImGui::Separator();
	if (!ops_.empty() && calTotal_ > 0) {
		ImGui::TextUnformatted(T("Measuring, do not touch the probes..."));
		ImGui::ProgressBar(1.0f - (float)ops_.size() / calTotal_, ImVec2(-1, 0));
	} else if (!calResult_.empty()) {
		ImGui::PushTextWrapPos(420);
		ImGui::TextColored(cal_.openValid() ? kGood : kWarn, "%s", calResult_.c_str());
		ImGui::PopTextWrapPos();
		if (BigButton(TL("OK", "calok").c_str(), kGood, ImVec2(-1, 34))) ImGui::CloseCurrentPopup();
	} else {
		ImGui::PushTextWrapPos(420);
		ImGui::TextUnformatted(T("1. Take both probes off the board: they must not touch anything or each other."));
		ImGui::TextUnformatted(T("2. Press Start. The tester measures its zero on all three ranges and matches channel B to A."));
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		ImGui::BeginDisabled(!Connected());
		if (BigButton(TL("Start", "calstart").c_str(), kGood, ImVec2(200, 34))) StartCalibration();
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button(TL("Later", "callater").c_str(), ImVec2(-1, 34))) ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}

void TesterPanel::DrawInstruction(TesterHost &host) {
	auto &nodes = analysis_.Nodes();
	float big   = ImGui::GetStyle().FontSizeBase * 1.45f;
	ImGui::BeginChild("instr", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
	if (!board_) {
		ImGui::PushFont(nullptr, big);
		ImGui::TextUnformatted(T("Open a boardview (File > Open)"));
		ImGui::PopFont();
		ImGui::TextDisabled("%s", T("The live curve works without one."));
	} else if (target_ < 0 || target_ >= (int)nodes.size()) {
		ImGui::PushFont(nullptr, big);
		ImGui::TextUnformatted(T("Ready to probe"));
		ImGui::PopFont();
		ImGui::TextDisabled("%s", T("Press Start, or click any pin on the board."));
		if (BigButton(TL("Start", "start").c_str(), kGood, ImVec2(160, 0))) {
			walkPos_ = -1;
			Advance(+1, true, host);
		}
	} else {
		NodeInfo &n = nodes[target_];
		// verdict badge on the right
		const char *verdict = nullptr;
		ImVec4 vcol         = kDim;
		const Measurement *m = session_.Get(n.name);
		if (m) {
			int sev = NodeSeverity(n.name);
			verdict = sev >= 3 ? T("FAULT") : sev == 2 ? T("SUSPICIOUS") : sev == 1 ? T("CHECK") : T("OK");
			vcol    = sev >= 3 ? kBad : sev == 2 ? kWarn : sev == 1 ? kAccent : kGood;
		} else if (Connected() && !live_.empty()) {
			CurveFeatures F = Analyse(live_, cal_);
			if (F.cls == kClassOpen && !n.Accepts(kClassOpen)) {
				verdict = T("TOUCH THE POINT");
				vcol    = kDim;
			} else {
				verdict = n.Accepts(F.cls) ? T("LOOKS OK") : T("NOT EXPECTED");
				vcol    = n.Accepts(F.cls) ? kGood : kWarn;
			}
		}
		if (ImGui::GetTime() < flashUntil_) {
			verdict = T("RECORDED");
			vcol    = kGood;
		}
		float bw = 170;
		ImGui::BeginGroup();
		ImGui::PushTextWrapPos(verdict ? ImGui::GetWindowWidth() - bw - 24 : 0.0f);
		ImGui::TextDisabled("%s", T("Put the red probe on"));
		ImGui::PushFont(nullptr, big);
		ImGui::TextColored(kAccent, "%s", targetPin_ ? PinLabel(*targetPin_).c_str() : "?");
		ImGui::PopFont();
		ImGui::Text("%s  |  %s  |  %s %s", targetPin_ ? SideName(*targetPin_) : "", T("black clip on GND"), T("net"), n.name.c_str());
		if (targetPin_ && analysis_.ProbeScore(*targetPin_) < BoardAnalysis::kUnreachable) {
			ImGui::PushStyleColor(ImGuiCol_Text, kWarn);
			ImGui::TextWrapped("%s", T("This point is under the chip (BGA ball / thermal pad): the probe cannot touch it, and the net has no other point. Probe a via or trace of this net, or skip it - otherwise it records as OPEN."));
			ImGui::PopStyleColor();
		}
		ImGui::PopTextWrapPos();
		ImGui::EndGroup();
		if (verdict) {
			ImGui::SameLine(ImGui::GetWindowWidth() - bw - 12);
			ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.15f);
			ImGui::PushStyleColor(ImGuiCol_Button, vcol);
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, vcol);
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, vcol);
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.05f, 0.05f, 0.05f, 1));
			ImGui::Button(verdict, ImVec2(bw, big * 2.4f));
			ImGui::PopStyleColor(4);
			ImGui::PopFont();
		}
	}
	ImGui::EndChild();
}

static void DrawCurve(ImDrawList *dl, const Curve &c, ImVec2 o, float half, float vs, float is, ImU32 col, float thick) {
	if (c.v.size() < 2) return;
	std::vector<ImVec2> pts;
	for (size_t k = 0; k <= c.v.size(); k++) {
		size_t j = k % c.v.size();
		float x  = o.x + c.v[j] / vs * half;
		float y  = o.y - c.i[j] / is * half;
		x        = std::max(o.x - half, std::min(o.x + half, x));
		y        = std::max(o.y - half, std::min(o.y + half, y));
		pts.push_back(ImVec2(x, y));
	}
	dl->AddPolyline(pts.data(), (int)pts.size(), col, 0, thick);
}

void TesterPanel::DrawPlot(float size) {
	ImVec2 p0 = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton("##plot", ImVec2(size, size));
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 p1(p0.x + size, p0.y + size);
	dl->AddRectFilled(p0, p1, IM_COL32(18, 22, 26, 255), 4.0f);
	float half = size * 0.5f - 6;
	ImVec2 o(p0.x + size * 0.5f, p0.y + size * 0.5f);
	for (int k = -4; k <= 4; k++) {
		float d   = half * k / 4.0f;
		ImU32 col = k == 0 ? IM_COL32(110, 110, 110, 255) : IM_COL32(45, 50, 55, 255);
		dl->AddLine(ImVec2(o.x + d, o.y - half), ImVec2(o.x + d, o.y + half), col);
		dl->AddLine(ImVec2(o.x - half, o.y + d), ImVec2(o.x + half, o.y + d), col);
	}

	bool liveOn = Connected() && !live_.empty();
	int range   = liveOn ? live_.range : dev_.Range();
	const Measurement *stored = nullptr, *ref = nullptr;
	if (target_ >= 0) {
		const std::string &n = analysis_.Nodes()[target_].name;
		stored               = session_.Get(n);
		if (haveRef_) ref = reference_.Get(n);
	}
	const Curve *st = stored ? stored->OnRange(range) : nullptr;
	const Curve *rf = ref ? ref->OnRange(range) : nullptr;
	if (!liveOn && stored && !st) {
		st    = stored->Best(cal_);
		range = st ? st->range : range;
		rf    = ref ? ref->OnRange(range) : nullptr;
	}

	// scale: the short-circuit current and drive voltage, grown to whatever is on screen
	float vpk = liveOn ? live_.VPeak() : (st ? st->VPeak() : 3.5f);
	if (vpk < 0.2f) vpk = 3.5f;
	float rs   = (range >= 1 && range <= 3) ? cal_.rs[range] : 10000.0f;
	float vmax = vpk, imax = vpk / rs * 1000.0f;
	auto grow = [&](const Curve *c) {
		if (!c) return;
		for (size_t k = 0; k < c->v.size(); k++) {
			vmax = std::max(vmax, std::fabs(c->v[k]));
			imax = std::max(imax, std::fabs(c->i[k]));
		}
	};
	if (liveOn) grow(&live_);
	grow(st);
	grow(rf);
	float vs = vmax * 1.1f, is = imax * 1.1f;

	if (rf) DrawCurve(dl, *rf, o, half, vs, is, kColRef, 1.5f);
	if (st) DrawCurve(dl, *st, o, half, vs, is, kColStore, 2.0f);
	if (liveOn) DrawCurve(dl, live_, o, half, vs, is, kColLive, 2.5f);

	char b[64];
	ImU32 lab = IM_COL32(150, 150, 150, 255);
	snprintf(b, sizeof(b), "%.2g V", vs);
	dl->AddText(ImVec2(p1.x - ImGui::CalcTextSize(b).x - 4, o.y + 2), lab, b);
	snprintf(b, sizeof(b), "-%.2g", vs);
	dl->AddText(ImVec2(p0.x + 4, o.y + 2), lab, b);
	snprintf(b, sizeof(b), "%.3g mA", is);
	dl->AddText(ImVec2(o.x + 4, p0.y + 2), lab, b);
	snprintf(b, sizeof(b), "Rs %s%s", kRangeLabels[std::max(0, std::min(3, range))], autoRange_ ? " (auto)" : "");
	dl->AddText(ImVec2(p0.x + 4, p0.y + 2), lab, b);
	float ly = p1.y - ImGui::GetTextLineHeight() - 2;
	float lx = p0.x + 4;
	dl->AddText(ImVec2(lx, ly), kColLive, T("live"));
	lx += ImGui::CalcTextSize(T("live")).x + 12;
	dl->AddText(ImVec2(lx, ly), kColStore, T("stored"));
	lx += ImGui::CalcTextSize(T("stored")).x + 12;
	if (haveRef_) dl->AddText(ImVec2(lx, ly), kColRef, T("good board"));
	if (ImGui::GetTime() < flashUntil_) dl->AddRect(p0, p1, IM_COL32(80, 220, 110, 255), 4.0f, 0, 4.0f);
}

void TesterPanel::DrawNetInfo(TesterHost &host) {
	auto &nodes = analysis_.Nodes();
	float w     = ImGui::GetContentRegionAvail().x;
	if (board_ && target_ >= 0 && target_ < (int)nodes.size()) {
		NodeInfo &n = nodes[target_];
		ImGui::PushTextWrapPos(0);
		if (n.nets.size() > 1) {
			std::string others;
			for (Net *x : n.nets)
				if (x->name != n.name) others += (others.empty() ? "" : ", ") + x->name;
			ImGui::TextDisabled("+ %s", others.c_str());
		}
		ImGui::TextDisabled("%s", T("Expected"));
		ImGui::Text("%s", n.expectedText.empty() ? "-" : n.expectedText.c_str());
		if (Connected() && !live_.empty()) {
			CurveFeatures F = Analyse(live_, cal_);
			ImGui::TextColored(ImColor(kColLive), "%s: %s", T("Live"), F.summary.c_str());
			if (liveRaw_.overruns) ImGui::TextColored(kWarn, T("ADC too slow (%d): lower the frequency"), liveRaw_.overruns);
		}
		if (const Measurement *m = session_.Get(n.name)) {
			const Curve *best = m->Best(cal_);
			if (best) ImGui::TextColored(ImColor(kColStore), "%s: %s", T("Stored"), Analyse(*best, cal_).summary.c_str());
		}
		if (haveRef_) {
			const Measurement *r = reference_.Get(n.name);
			const Measurement *s = session_.Get(n.name);
			if (r) {
				const Curve *best = r->Best(cal_);
				if (best) ImGui::TextColored(ImColor(kColRef), "%s: %s", T("Good board"), Analyse(*best, cal_).summary.c_str());
				if (s) {
					float d = MeasDistance(*s, *r, cal_);
					if (d >= 0) ImGui::TextColored(d >= aset_.refWarn ? kBad : kGood, T("difference %.0f%%"), d);
				}
			} else
				ImGui::TextDisabled("%s", T("Good board: not measured"));
		}
		ImGui::PopTextWrapPos();
	}
	ImGui::Spacing();

	bool can = Connected() && ops_.empty() && target_ >= 0;
	ImGui::BeginDisabled(!can);
	const char *rec = !ops_.empty() && recordBatch_ ? T("Recording...") : T("Record  [Enter]");
	if (BigButton((std::string(rec) + "##rec").c_str(), kGood, ImVec2(w, 40))) Record();
	ImGui::EndDisabled();
	if (allRanges_) Help(T("Records the curve on all three ranges (about 1 second)."));
	float sp = ImGui::GetStyle().ItemSpacing.x;
	float bw = (w - sp) / 2;
	ImGui::BeginDisabled(!board_);
	if (ImGui::Button(TL("< Back", "prev").c_str(), ImVec2(bw, 0))) Advance(-1, false, host);
	Help(T("Previous net [PgUp]"));
	ImGui::SameLine();
	if (ImGui::Button(TL("Skip >", "skip").c_str(), ImVec2(bw, 0))) Advance(+1, true, host);
	Help(T("Next unmeasured net [PgDn]"));
	bool other = target_ >= 0 && analysis_.Nodes()[target_].probePins.size() > 1;
	if (ImGui::Button(TL("Show", "show").c_str(), ImVec2(other ? bw : w, 0)) && target_ >= 0) SetTarget(target_, host, targetPin_);
	Help(T("Centre the board on the probe point again"));
	if (other) {
		ImGui::SameLine();
		if (ImGui::Button(TL("Other point", "other").c_str(), ImVec2(bw, 0))) {
			auto &pp = analysis_.Nodes()[target_].probePins;
			size_t k = 0;
			for (; k < pp.size(); k++)
				if (pp[k] == targetPin_) break;
			// next reachable one (all of them if none is)
			size_t next = (k + 1) % pp.size();
			for (size_t t = 0; t < pp.size(); t++) {
				size_t j = (k + 1 + t) % pp.size();
				if (analysis_.ProbeScore(*pp[j]) >= BoardAnalysis::kUnreachable) {
					next = j;
					break;
				}
			}
			SetTarget(target_, host, pp[next]);
		}
		Help(T("Another point on this net, if the suggested one is hard to reach"));
	}
	ImGui::EndDisabled();
}

void TesterPanel::DrawNets(TesterHost &host) {
	if (findingsStale_) RunAnalysis();
	std::map<std::string, int> sev;
	for (auto &f : findings_) sev[f.node] = std::max(sev[f.node], f.severity);
	ImGui::SetNextItemWidth(220);
	ImGui::InputTextWithHint("##filter", T("search net"), filter_, sizeof(filter_));
	auto &nodes = analysis_.Nodes();
	std::vector<int> rows;
	std::string flt = filter_;
	for (auto &ch : flt) ch = (char)toupper((unsigned char)ch);
	for (int k : walk_) {
		if (!flt.empty()) {
			std::string nm = nodes[k].name;
			for (auto &ch : nm) ch = (char)toupper((unsigned char)ch);
			if (nm.find(flt) == std::string::npos) continue;
		}
		rows.push_back(k);
	}
	ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable;
	if (ImGui::BeginTable("nets", 3, tf, ImVec2(0, ImGui::GetContentRegionAvail().y))) {
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn(T("Net"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
		ImGui::TableSetupColumn(T("Measured"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
		ImGui::TableSetupColumn("!", ImGuiTableColumnFlags_WidthFixed, 20.0f);
		ImGui::TableHeadersRow();
		ImGuiListClipper clip;
		clip.Begin((int)rows.size());
		while (clip.Step()) {
			for (int r = clip.DisplayStart; r < clip.DisplayEnd; r++) {
				NodeInfo &n = nodes[rows[r]];
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::PushID(rows[r]);
				if (ImGui::Selectable(n.name.c_str(), rows[r] == target_, ImGuiSelectableFlags_SpanAllColumns)) SetTarget(rows[r], host);
				ImGui::PopID();
				ImGui::TableNextColumn();
				const Measurement *m = session_.Get(n.name);
				const Curve *best    = m ? m->Best(cal_) : nullptr;
				if (best)
					ImGui::TextUnformatted(Analyse(*best, cal_).summary.c_str());
				else
					ImGui::TextDisabled("-");
				ImGui::TableNextColumn();
				auto it = sev.find(n.name);
				if (it != sev.end()) ImGui::TextColored(ImColor(kColSev[it->second]), it->second >= 3 ? "!!" : "!");
			}
		}
		ImGui::EndTable();
	}
}

void TesterPanel::DrawReport(TesterHost &host) {
	if (findingsStale_) RunAnalysis();
	int n3 = 0, n2 = 0, shown = 0;
	bool filt = reportInScope_ && scopeMode_ != kScopeAll;
	for (auto &f : findings_) {
		if (filt && !InScope(f.node)) continue;
		shown++;
		if (f.severity >= 3)
			n3++;
		else if (f.severity == 2)
			n2++;
	}
	char b[200];
	int measured = 0;
	for (auto &kv : session_.meas)
		if (!filt || InScope(kv.first)) measured++;
	snprintf(b, sizeof(b), T("%d nets measured: %d likely faults, %d suspicious, %d notes"), measured, n3, n2, shown - n3 - n2);
	ImGui::TextColored(n3 ? kBad : n2 ? kWarn : kGood, "%s", b);
	if (filt) {
		std::string note = std::string("(") + T("only the chosen area") + ")";
		SameLineIfFits(note.c_str());
		ImGui::TextDisabled("%s", note.c_str());
	}
	if (haveRef_) {
		ImGui::SameLine();
		ImGui::TextDisabled(T("(compared with a good board: %d nets)"), (int)reference_.meas.size());
	}

	if (ImGui::Button(TL("This board is GOOD: use it as reference", "useref").c_str())) {
		std::string err;
		if (session_.Save(refPath_, err)) {
			reference_.Load(refPath_, err);
			haveRef_       = true;
			findingsStale_ = true;
			msg_           = T("saved as the good-board reference; next boards of this model are compared with it");
		} else
			msg_ = err;
	}
	Help(T("Do this after probing a known-good board. Later sessions on the same boardview are compared with it automatically."));
	SameLineIfFits(TL("Next board...", "newsession").c_str());
	if (ImGui::Button(TL("Next board...", "newsession").c_str())) ImGui::OpenPopup("newsession");
	Help(T("Start over for another board of the same model"));
	if (ImGui::BeginPopup("newsession")) {
		ImGui::TextUnformatted(T("Start over for another board? The current curves are kept in a .vitest.bak file."));
		if (ImGui::Button(TL("Yes, new board", "yesnew").c_str())) {
			std::string err;
			session_.dirty = true;
			session_.Save(sessionPath_ + ".bak", err);
			session_.Clear();
			session_.dirty = true;
			Autosave();
			findingsStale_ = true;
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if (ImGui::Button(TL("Cancel", "cancelnew").c_str())) ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
	SameLineIfFits(TL("Load reference...", "loadref").c_str());
	if (ImGui::Button(TL("Load reference...", "loadref").c_str())) {
		auto p = show_file_picker(false);
		if (!p.empty()) {
			std::string err;
			if (reference_.Load(p.string(), err)) {
				haveRef_       = true;
				findingsStale_ = true;
				msg_           = std::string(T("reference")) + ": " + p.string();
			} else
				msg_ = err;
		}
	}
	if (haveRef_) {
		ImGui::SameLine();
		if (ImGui::SmallButton(TL("x", "unref").c_str())) {
			haveRef_ = false;
			reference_.Clear();
			findingsStale_ = true;
		}
		Help(T("Stop comparing with the good board"));
	}
	ImGui::Separator();
	ImGui::BeginChild("findings");
	if (shown == 0) ImGui::TextDisabled("%s", measured == 0 ? T("Nothing measured yet.") : T("No problems found."));
	for (size_t k = 0; k < findings_.size(); k++) {
		auto &f = findings_[k];
		if (filt && !InScope(f.node)) continue;
		ImGui::PushID((int)k);
		ImGui::PushStyleColor(ImGuiCol_Text, kColSev[std::max(0, std::min(3, f.severity))]);
		std::string label = std::string(f.severity >= 3 ? T("[FAULT] ") : f.severity == 2 ? T("[SUSPECT] ") : T("[note] ")) + f.node;
		if (ImGui::Selectable(label.c_str())) {
			int idx = analysis_.NodeIndexOfNet(f.node);
			if (idx >= 0) {
				const Measurement *m = session_.Get(f.node);
				SetTarget(idx, host, m ? FindPin(m->where) : nullptr);
			}
		}
		ImGui::PopStyleColor();
		ImGui::Indent();
		ImGui::TextWrapped("%s", f.what.c_str());
		ImGui::Unindent();
		ImGui::PopID();
	}
	ImGui::EndChild();
}

void TesterPanel::DrawSettings(TesterHost &host) {
	ImGui::SeparatorText(T("Interface"));
	{
		int lang = GetLanguage();
		ImGui::SetNextItemWidth(200);
		if (ImGui::BeginCombo(TL("Language", "lang").c_str(), LanguageName(lang))) {
			for (int l = 0; l < kLangCount; l++)
				if (ImGui::Selectable(LanguageName(l), l == lang)) {
					if (host.setLanguage)
						host.setLanguage(l);
					else
						SetLang(l);
				}
			ImGui::EndCombo();
		}
		if (host.setTheme && host.isDark) {
			int dark = host.isDark() ? 1 : 0;
			ImGui::TextUnformatted(T("Theme"));
			ImGui::SameLine();
			if (ImGui::RadioButton(TL("Dark", "thd").c_str(), &dark, 1)) host.setTheme(true);
			ImGui::SameLine();
			if (ImGui::RadioButton(TL("Light", "thl").c_str(), &dark, 0)) host.setTheme(false);
		}
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", T("Also in the View menu. The tester window: View > V-I Tester, the button in the menu bar, or F2."));
		ImGui::PopStyleColor();
	}

	ImGui::SeparatorText(T("Measuring"));
	if (ImGui::Checkbox(TL("Pick the range automatically", "autorange").c_str(), &autoRange_)) conf_.WriteBool("testerAutoRange", autoRange_);
	Help(T("The live view switches Rs (1k / 10k / 100k) so the curve shows the most."));
	if (!autoRange_) {
		int range = dev_.Range();
		for (int r = 1; r <= 3; r++) {
			ImGui::SameLine();
			if (ImGui::RadioButton(kRangeLabels[r], range == r)) {
				dev_.SetRange(r);
				conf_.WriteInt("testerRange", r);
			}
		}
	}
	if (ImGui::Checkbox(TL("Record on all three ranges", "allranges").c_str(), &allRanges_)) conf_.WriteBool("testerAllRanges", allRanges_);
	Help(T("Best for comparing boards: a fault can show on one range only. Takes about 1 second per point."));

	int ai = 2;
	for (int k = 0; k < 4; k++)
		if (kAmpSteps[k] == dev_.Amp()) ai = k;
	ImGui::SetNextItemWidth(200);
	if (ImGui::BeginCombo(TL("Probe voltage", "amp").c_str(), kAmpVolts[ai])) {
		for (int k = 0; k < 4; k++) {
			std::string l = std::string(kAmpVolts[k]) + (k == 3 ? std::string("  ") + T("(clips on the prototype)") : "");
			if (ImGui::Selectable(l.c_str(), k == ai)) {
				dev_.SetAmp(kAmpSteps[k]);
				conf_.WriteInt("testerAmp", kAmpSteps[k]);
			}
		}
		ImGui::EndCombo();
	}
	Help(T("Lower voltage is gentler on the board and keeps diodes from conducting; compare boards at the same voltage."));
	int fi = dev_.Freq() == 50 ? 0 : 1;
	ImGui::SetNextItemWidth(200);
	const char *fl[] = {"50 Hz", "100 Hz"};
	if (ImGui::Combo(TL("Frequency", "freq").c_str(), &fi, fl, 2)) {
		dev_.SetFreq(kFreqs[fi]);
		conf_.WriteInt("testerFreq", kFreqs[fi]);
	}
	{
		const char *dn[] = {T("off"), T("normal"), T("strong")};
		ImGui::SetNextItemWidth(200);
		if (ImGui::Combo(TL("Noise reduction", "denoise").c_str(), &denoise_, dn, 3)) {
			conf_.WriteInt("testerDenoise", denoise_);
			ApplyDenoise();
		}
		Help(T("Smooths every curve along the period and averages live frames while the probe stays on one point. Strong also takes twice as many periods per frame (slower response)."));
	}
	ImGui::SetNextItemWidth(200);
	ImGui::SliderInt(TL("Averaged periods", "periods").c_str(), &recordPeriods_, 4, 64);
	Help(T("Periods averaged by the tester for each recorded curve. More = less noise, slower recording."));
	bool live = dev_.Live();
	if (ImGui::Checkbox(TL("Live curve", "live").c_str(), &live)) dev_.SetLive(live);

	ImGui::SeparatorText(T("Walk through the board"));
	ImGui::Checkbox(TL("Click a pin on the board = probe that net", "follow").c_str(), &followSelection_);
	ImGui::Checkbox(TL("After recording go to the next net", "autoadv").c_str(), &autoAdvance_);
	bool rebuild = false;
	int ord      = (int)order_;
	const char *ords[] = {T("by position on the board"), T("by net name")};
	ImGui::SetNextItemWidth(220);
	if (ImGui::Combo(TL("Order", "order").c_str(), &ord, ords, 2)) {
		order_  = (Order)ord;
		rebuild = true;
	}
	rebuild |= ImGui::Checkbox(TL("Skip nets without a prediction (connector only etc.)", "skipnp").c_str(), &skipNoPrediction_);
	rebuild |= ImGui::Checkbox(TL("Only nets with IC / semiconductor pins", "onlysemi").c_str(), &onlySemi_);
	{
		int hidden = 0;
		for (auto &nd : analysis_.Nodes())
			if (!nd.isGround && !nd.probeScore.empty() && nd.probeScore[0] < BoardAnalysis::kUnreachable) hidden++;
		char lbl[200];
		snprintf(lbl, sizeof(lbl), T("Skip nets that can only be reached under a chip (%d: BGA-to-BGA lines)"), hidden);
		if (ImGui::Checkbox((std::string(lbl) + "###skiphidden").c_str(), &skipHidden_)) {
			rebuild = true;
			conf_.WriteBool("testerSkipHidden", skipHidden_);
		}
		Help(T("DDR lines between the CPU and memory chips etc. have pads only under the packages. Probe them on vias (scratch the mask) or on the other side of a series resistor, if any."));
	}
	if (rebuild) BuildWalk();

	ImGui::SeparatorText(T("Report"));
	ImGui::SetNextItemWidth(150);
	if (ImGui::SliderFloat(TL("good board: suspicious from", "rw").c_str(), &aset_.refWarn, 3, 50, "%.0f%%")) findingsStale_ = true;
	ImGui::SetNextItemWidth(150);
	if (ImGui::SliderFloat(TL("good board: fault from", "rf").c_str(), &aset_.refFault, 5, 80, "%.0f%%")) findingsStale_ = true;
	ImGui::SetNextItemWidth(150);
	if (ImGui::SliderFloat(TL("similar nets: suspicious from", "gw").c_str(), &aset_.groupWarn, 3, 50, "%.0f%%")) findingsStale_ = true;

	ImGui::SeparatorText(T("Hardware"));
	const char *keys[] = {"", "testerRs1", "testerRs2", "testerRs3"};
	for (int r = 1; r <= 3; r++) {
		ImGui::SetNextItemWidth(150);
		char lbl[64];
		snprintf(lbl, sizeof(lbl), "%s %s (K%d), %s##rs%d", "Rs", kRangeLabels[r], r, T("ohm"), r);
		if (ImGui::InputFloat(lbl, &cal_.rs[r], 0, 0, "%.1f", ImGuiInputTextFlags_EnterReturnsTrue)) {
			if (cal_.rs[r] < 1) cal_.rs[r] = 1;
			conf_.WriteFloat(keys[r], cal_.rs[r]);
			live_          = ToCurve(liveRaw_, cal_);
			findingsStale_ = true;
		}
	}
	Help(T("Measured values of your range resistors. Press Enter to apply."));
	ImGui::TextDisabled(T("Zero A/B per range: %.0f/%.0f, %.0f/%.0f, %.0f/%.0f mV; B gain %.3f"), cal_.zeroA[1], cal_.zeroB[1], cal_.zeroA[2],
	                    cal_.zeroB[2], cal_.zeroA[3], cal_.zeroB[3], cal_.kB);
	if (!liveRaw_.a.empty()) {
		float amin = 1e9f, amax = -1e9f, bmin = 1e9f, bmax = -1e9f;
		for (size_t k = 0; k < liveRaw_.a.size(); k++) {
			amin = std::min(amin, liveRaw_.a[k]);
			amax = std::max(amax, liveRaw_.a[k]);
			bmin = std::min(bmin, liveRaw_.b[k]);
			bmax = std::max(bmax, liveRaw_.b[k]);
		}
		ImGui::TextDisabled(T("Raw ADC now (R%d): A %.0f..%.0f mV, B %.0f..%.0f mV"), liveRaw_.range, amin, amax, bmin, bmax);
		Help(T("For troubleshooting: both channels should swing around their zero and stay inside about 150..2450 mV."));
	}
	if (dev_.IsSim()) {
		const char *simLabels[] = {T("Auto (from net)"), T("Open circuit"), T("Short"), "4.7 kOhm", "100 nF", T("Diode to GND"), T("IC pin"),
		                           T("IC pin + 100 nF"), "10 uF", T("Auto, damaged board")};
		ImGui::SetNextItemWidth(220);
		if (ImGui::Combo(TL("Simulated load", "sim").c_str(), &simMode_, simLabels, IM_ARRAYSIZE(simLabels))) UpdateSimLoad();
	}
}

// ------------------------------------------------------------------ main window

void TesterPanel::Draw(bool *open, TesterHost &host) {
	LoadConfig();
	if (!autoConnectTried_) {
		autoConnectTried_ = true;
		// reconnect to the port that worked last time
		if (portSel_ != "AUTO" && portSel_ != "SIM" && conf_.ParseBool("testerAutoConnect", true)) dev_.Connect(portSel_);
	}
	justRecorded_ = false;
	if (rectDragging_ && !ImGui::IsMouseDown(0)) FinishRect();
	PollDevice(host);
	if (justRecorded_ && autoAdvance_) Advance(+1, true, host);

	// follow the board selection
	if (followSelection_ && host.selectedPin) {
		auto sel = host.selectedPin();
		if (sel && sel != lastSelected_) {
			lastSelected_ = sel;
			if (sel->net) {
				int idx = analysis_.NodeIndexOfNet(sel->net->name);
				if (idx >= 0) {
					target_    = idx;
					targetPin_ = sel;
					walkPos_   = -1;
					for (size_t k = 0; k < walk_.size(); k++)
						if (walk_[k] == idx) walkPos_ = (int)k;
					armed_ = false;
					UpdateSimLoad();
				}
			}
		}
	}

	ImGuiIO &io = ImGui::GetIO();
	if (!io.WantTextInput && board_ && host.isPressed && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) {
		if (host.isPressed("TesterRecord")) Record();
		if (host.isPressed("TesterNext")) Advance(+1, true, host);
		if (host.isPressed("TesterPrev")) Advance(-1, false, host);
	}

	// dock to the right edge at start and whenever the main window is resized
	if (io.DisplaySize.x != lastDisplay_.x || io.DisplaySize.y != lastDisplay_.y) {
		float w = std::min(680.0f, std::max(560.0f, io.DisplaySize.x * 0.40f));
		ImGui::SetNextWindowSize(ImVec2(w, std::max(300.0f, io.DisplaySize.y - 70)));
		ImGui::SetNextWindowPos(ImVec2(std::max(0.0f, io.DisplaySize.x - w - 8), 35));
		lastDisplay_ = io.DisplaySize;
	}
	std::string title = TL("V-I Tester", "vitester");
	if (!ImGui::Begin(title.c_str(), open)) {
		ImGui::End();
		return;
	}
	ThemeColours(host.isDark ? host.isDark() : true);
	host.panelMin = ImGui::GetWindowPos();
	host.panelMax = ImVec2(host.panelMin.x + ImGui::GetWindowSize().x, host.panelMin.y + ImGui::GetWindowSize().y);

	DrawHeader(host);
	DrawCalibrationPopup();
	ImGui::Spacing();
	DrawInstruction(host);

	float w    = ImGui::GetContentRegionAvail().x;
	float size = std::max(220.0f, std::min(w * 0.52f, 360.0f));
	DrawPlot(size);
	ImGui::SameLine();
	ImGui::BeginGroup();
	DrawNetInfo(host);
	ImGui::EndGroup();

	if (ImGui::Checkbox(TL("Hands-free: record when the probe is steady", "autorec").c_str(), &autoRecord_)) {
		conf_.WriteBool("testerAutoRecord", autoRecord_);
		armed_ = false;
	}
	Help(T("Records automatically once the curve stops changing, then moves on. Lift the probe between points. Nets that are open by design still need Enter."));
	if (!msg_.empty()) ImGui::TextWrapped("%s", msg_.c_str());
	ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
	ImGui::TextWrapped("%s", T("Enter = record   PgDn = skip   PgUp = back   click a pin = probe that net"));
	ImGui::PopStyleColor();

	ImGui::Separator();
	if (ImGui::BeginTabBar("testertabs")) {
		if (board_ && ImGui::BeginTabItem(TL("Report", "tabreport").c_str())) {
			DrawReport(host);
			ImGui::EndTabItem();
		}
		if (board_ && ImGui::BeginTabItem(TL("Nets", "tabnets").c_str())) {
			DrawNets(host);
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem(TL("Settings", "tabsettings").c_str())) {
			DrawSettings(host);
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::End();
}

void TesterPanel::DrawBoardOverlay(ImDrawList *draw, TesterHost &host) {
	if (!board_ || !host.coordToScreen) return;
	// the chosen area
	ImU32 areaCol = IM_COL32(90, 170, 255, 200);
	if ((scopeMode_ == kScopeRect && rectValid_) || rectDragging_) {
		ImVec2 a = host.coordToScreen(rectA_.x, rectA_.y), b = host.coordToScreen(rectB_.x, rectB_.y);
		ImVec2 mn(std::min(a.x, b.x), std::min(a.y, b.y)), mx(std::max(a.x, b.x), std::max(a.y, b.y));
		draw->AddRectFilled(mn, mx, IM_COL32(90, 170, 255, rectDragging_ ? 40 : 18));
		draw->AddRect(mn, mx, areaCol, 0, 0, 2.0f);
	}
	if (scopeMode_ == kScopePart && scopePartFound_) {
		ImVec2 c = host.coordToScreen(partCentre_.x, partCentre_.y);
		ImVec2 e = host.coordToScreen(partCentre_.x + partRadius_, partCentre_.y);
		float r  = std::sqrt((e.x - c.x) * (e.x - c.x) + (e.y - c.y) * (e.y - c.y));
		draw->AddCircle(c, r, areaCol, 64, 2.0f);
	}
	if (scopeMode_ != kScopeAll && walk_.size() < 3000) {
		// every point to probe: grey = still to do, green = measured
		int side = host.currentSide ? host.currentSide() : 0;
		auto &nodes = analysis_.Nodes();
		for (int k : walk_) {
			auto pin = ProbePinFor(k, side);
			if (!pin) continue;
			ImVec2 s  = host.coordToScreen(pin->position.x, pin->position.y);
			bool done = session_.Get(nodes[k].name) != nullptr;
			draw->AddCircleFilled(s, 3.5f, done ? IM_COL32(80, 220, 110, 230) : IM_COL32(200, 200, 210, 170), 10);
		}
	}
	if (drawingRect_) {
		ImVec2 m = ImGui::GetMousePos();
		const char *hint = T("drag over the area, Esc = cancel");
		ImVec2 ts = ImGui::CalcTextSize(hint);
		draw->AddRectFilled(ImVec2(m.x + 14, m.y + 14), ImVec2(m.x + 22 + ts.x, m.y + 18 + ts.y), IM_COL32(0, 0, 0, 200), 3.0f);
		draw->AddText(ImVec2(m.x + 18, m.y + 16), areaCol, hint);
	}
	// findings: rings on the probe points of suspicious nets
	if (!findingsStale_) {
		std::map<std::string, int> sev;
		for (auto &f : findings_) sev[f.node] = std::max(sev[f.node], f.severity);
		for (auto &kv : sev) {
			if (kv.second < 2) continue;
			if (reportInScope_ && scopeMode_ != kScopeAll && !InScope(kv.first)) continue;
			const Measurement *m = session_.Get(kv.first);
			if (!m) continue;
			auto pin = FindPin(m->where);
			if (!pin) continue;
			ImVec2 s = host.coordToScreen(pin->position.x, pin->position.y);
			draw->AddCircle(s, 10, kColSev[kv.second], 24, 3.0f);
		}
	}
	if (!targetPin_) return;
	ImVec2 s = host.coordToScreen(targetPin_->position.x, targetPin_->position.y);
	float t  = (float)ImGui::GetTime();
	float r  = 14.0f + 5.0f * std::sin(t * 6.0f);
	ImU32 c  = IM_COL32(255, 210, 40, 255);
	draw->AddCircle(s, r, c, 32, 3.0f);
	draw->AddCircle(s, r + 9, IM_COL32(255, 210, 40, 90), 32, 2.0f);
	draw->AddLine(ImVec2(s.x - 40, s.y), ImVec2(s.x - r - 2, s.y), c, 2.0f);
	draw->AddLine(ImVec2(s.x + r + 2, s.y), ImVec2(s.x + 40, s.y), c, 2.0f);
	draw->AddLine(ImVec2(s.x, s.y - 40), ImVec2(s.x, s.y - r - 2), c, 2.0f);
	draw->AddLine(ImVec2(s.x, s.y + r + 2), ImVec2(s.x, s.y + 40), c, 2.0f);
	if (target_ >= 0) {
		std::string label = std::string(T("PROBE")) + "  " + analysis_.Nodes()[target_].name;
		ImVec2 ts         = ImGui::CalcTextSize(label.c_str());
		ImVec2 tp(s.x + 22, s.y - 34);
		draw->AddRectFilled(ImVec2(tp.x - 4, tp.y - 2), ImVec2(tp.x + ts.x + 4, tp.y + ts.y + 2), IM_COL32(0, 0, 0, 200), 3.0f);
		draw->AddText(tp, c, label.c_str());
	}
}

} // namespace Tester
