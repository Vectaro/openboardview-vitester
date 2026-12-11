#include "BoardAppearance.h"

#include "imgui/imgui.h"

#include "GUI/DPI.h"
#include "GUI/widgets.h"
#include "Tester/Lang.h"
using Tester::T;
using Tester::TRID;

namespace Preferences {

BoardAppearance::BoardAppearance(Confparse &obvconfig, Config &config)
	: obvconfig(obvconfig), config(config) {
}

void BoardAppearance::render() {
	RightAlignedText(T("Annotation flag size"), DPI(250));
	ImGui::SameLine();
	ImGui::InputInt(TRID("##annotationBoxSize"), &config.annotationBoxSize);

	RightAlignedText(T("Annotation flag offset"), DPI(250));
	ImGui::SameLine();
	ImGui::InputInt(TRID("##annotationBoxOffset"), &config.annotationBoxOffset);

	RightAlignedText(T("Pin-1/A1 count threshold"), DPI(250));
	ImGui::SameLine();
	if (ImGui::InputInt(TRID("##pinA1threshold"), &config.pinA1threshold)) {
		if (config.pinA1threshold < 1) config.pinA1threshold = 1;
	}

	RightAlignedText(T("Pin select masks"), DPI(250));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##pinSelectMasks"), &config.pinSelectMasks);

	RightAlignedText(T("Pin halo"), DPI(250));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##pinHalo"), &config.pinHalo);

	RightAlignedText(T("Halo diameter"), DPI(250));
	ImGui::SameLine();
	ImGui::InputFloat(TRID("##haloDiameter"), &config.pinHaloDiameter);

	RightAlignedText(T("Halo thickness"), DPI(250));
	ImGui::SameLine();
	ImGui::InputFloat(TRID("##haloThickness"), &config.pinHaloThickness);

	RightAlignedText(T("Show net web"), DPI(250));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##showNetWeb"), &config.showNetWeb);

	RightAlignedText(T("Net web thickness"), DPI(250));
	ImGui::SameLine();
	ImGui::InputInt(TRID("##netWebThickness"), &config.netWebThickness);

	RightAlignedText(T("Fill parts"), DPI(250));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##fillParts"), &config.fillParts);

	ImGui::SameLine();
	RightAlignedText(T("Fill board"), DPI(150));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##boardFill"), &config.boardFill);

	RightAlignedText(T("Board fill spacing"), DPI(250));
	ImGui::SameLine();
	ImGui::InputInt(TRID("##boardFillSpacing"), &config.boardFillSpacing);

	RightAlignedText(T("Show parts name"), DPI(250));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##showPartName"), &config.showPartName);

	ImGui::SameLine();
	RightAlignedText(T("Show pins name"), DPI(150));
	ImGui::SameLine();
	ImGui::Checkbox(TRID("##showPinName"), &config.showPinName);
}

} // namespace Preferences
