#include "Color.h"

#include "imgui/imgui.h"

#include "GUI/DPI.h"
#include "GUI/widgets.h"
#include "Tester/Lang.h"
using Tester::T;
using Tester::TRID;

namespace Preferences {


Color::Color(KeyBindings &keyBindings, Confparse &obvconfig, ColorScheme &colorScheme)
	: keyBindings(keyBindings), obvconfig(obvconfig), colorScheme(colorScheme) {
}

void Color::ColorPreferencesItem(
    const char *label, int label_width, const char *butlabel, const char *conflabel, int var_width, uint32_t *c) {
	std::string desc_id = "##ColorButton" + std::string(label);
	char buf[20];
	snprintf(buf, sizeof(buf), "%08X", ColorScheme::byte4swap(*c));
	RightAlignedText(label, label_width);
	ImGui::SameLine();
	ImGui::ColorButton(desc_id.c_str(), ImColor(*c));
	ImGui::SameLine();
	ImGui::PushItemWidth(var_width);
	if (ImGui::InputText(
	        butlabel, buf, sizeof(buf), ImGuiInputTextFlags_CharsNoBlank | ImGuiInputTextFlags_CharsHexadecimal, nullptr, buf)) {
		*c = ColorScheme::byte4swap(strtoll(buf, NULL, 16));
		snprintf(buf, sizeof(buf), "0x%08x", ColorScheme::byte4swap(*c));
		obvconfig.WriteStr(conflabel, buf);
	}
	ImGui::PopItemWidth();
}

void Color::menuItem() {
	if (ImGui::MenuItem(TRID("Colour Preferences"))) {
		shown = true;
	}
}

bool Color::render() {
	bool m_needsRedraw = false;
	bool p_open = true;

	//	ImGui::PushStyleColor(ImGuiCol_PopupBg, 0xffe0e0e0);
	ImGuiIO& io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), 0, ImVec2(0.5f, 0.5f));;
	if (ImGui::BeginPopupModal(TRID("Colour Preferences"), &p_open, ImGuiWindowFlags_AlwaysAutoResize)) {
		shown = false;

		ImGui::Dummy(ImVec2(1, DPI(5)));
		RightAlignedText(T("Base theme"), DPI(200));
		ImGui::SameLine();
		{
			int tc        = 0;
			const char *v = obvconfig.ParseStr("colorTheme", "dark");
			if (strcmp(v, "dark") == 0) {
				tc = 1;
			}
			if (ImGui::RadioButton(TRID("Light"), &tc, 0)) {
				obvconfig.WriteStr("colorTheme", "light");
				colorScheme.ThemeSetStyle("light");
				colorScheme.writeToConfig(obvconfig);
				m_needsRedraw = true;
			}
			ImGui::SameLine();
			if (ImGui::RadioButton(TRID("Dark"), &tc, 1)) {
				obvconfig.WriteStr("colorTheme", "dark");
				colorScheme.ThemeSetStyle("dark");
				colorScheme.writeToConfig(obvconfig);
				m_needsRedraw = true;
			}
		}
		ImGui::Dummy(ImVec2(1, DPI(5)));

		ColorPreferencesItem(T("Background"), DPI(200), "##Background", "backgroundColor", DPI(150), &colorScheme.backgroundColor);
		ColorPreferencesItem(T("Board fill"), DPI(200), "##Boardfill", "boardFillColor", DPI(150), &colorScheme.boardFillColor);
		ColorPreferencesItem(
		    T("Board outline"), DPI(200), "##BoardOutline", "boardOutlineColor", DPI(150), &colorScheme.boardOutlineColor);

		ImGui::Dummy(ImVec2(1, DPI(10)));
		ImGui::Text("%s", T("Parts"));
		ImGui::Separator();
		ColorPreferencesItem(T("Outline"), DPI(200), "##PartOutline", "partOutlineColor", DPI(150), &colorScheme.partOutlineColor);
		ColorPreferencesItem(T("Hull"), DPI(200), "##PartHull", "partHullColor", DPI(150), &colorScheme.partHullColor);
		ColorPreferencesItem(T("Fill"), DPI(200), "##PartFill", "partFillColor", DPI(150), &colorScheme.partFillColor);
		ColorPreferencesItem(T("Text"), DPI(200), "##PartText", "partTextColor", DPI(150), &colorScheme.partTextColor);
		ColorPreferencesItem(
		    T("Selected"), DPI(200), "##PartSelected", "partHighlightedColor", DPI(150), &colorScheme.partHighlightedColor);
		ColorPreferencesItem(T("Fill (selected)"),
		                     DPI(200),
		                     "##PartFillSelected",
		                     "partHighlightedFillColor",
		                     DPI(150),
		                     &colorScheme.partHighlightedFillColor);
		ColorPreferencesItem(T("Text (selected)"), DPI(200), "##PartHighlightedText", "partHighlightedTextColor", DPI(150), &colorScheme.partHighlightedTextColor);
		ColorPreferencesItem(T("Text background (selected)"),
		                     DPI(200),
		                     "##PartHighlightedTextBackground",
		                     "partHighlightedTextBackgroundColor",
		                     DPI(150),
		                     &colorScheme.partHighlightedTextBackgroundColor);

		ImGui::Dummy(ImVec2(1, DPI(10)));
		ImGui::Text("%s", T("Pins"));
		ImGui::Separator();
		ColorPreferencesItem(T("Default"), DPI(200), "##PinDefault", "pinDefaultColor", DPI(150), &colorScheme.pinDefaultColor);
		ColorPreferencesItem(
		    T("Default text"), DPI(200), "##PinDefaultText", "pinDefaultTextColor", DPI(150), &colorScheme.pinDefaultTextColor);
		ColorPreferencesItem(
		    T("Text background"), DPI(200), "##PinTextBackground", "pinTextBackgroundColor", DPI(150), &colorScheme.pinTextBackgroundColor);
		ColorPreferencesItem(T("Ground"), DPI(200), "##PinGround", "pinGroundColor", DPI(150), &colorScheme.pinGroundColor);
		ColorPreferencesItem(T("NC"), DPI(200), "##PinNC", "pinNotConnectedColor", DPI(150), &colorScheme.pinNotConnectedColor);
		ColorPreferencesItem(T("Test pad"), DPI(200), "##PinTP", "pinTestPadColor", DPI(150), &colorScheme.pinTestPadColor);
		ColorPreferencesItem(T("Test pad fill"), DPI(200), "##PinTPF", "pinTestPadFillColor", DPI(150), &colorScheme.pinTestPadFillColor);
		ColorPreferencesItem(T("A1/1 Pad"), DPI(200), "##PinA1", "pinA1PadColor", DPI(150), &colorScheme.pinA1PadColor);

		ColorPreferencesItem(T("Selected"), DPI(200), "##PinSelectedColor", "pinSelectedColor", DPI(150), &colorScheme.pinSelectedColor);
		ColorPreferencesItem(
		    T("Selected fill"), DPI(200), "##PinSelectedFillColor", "pinSelectedFillColor", DPI(150), &colorScheme.pinSelectedFillColor);
		ColorPreferencesItem(
		    T("Selected text"), DPI(200), "##PinSelectedTextColor", "pinSelectedTextColor", DPI(150), &colorScheme.pinSelectedTextColor);

		ColorPreferencesItem(T("Same Net"), DPI(200), "##PinSameNetColor", "pinSameNetColor", DPI(150), &colorScheme.pinSameNetColor);
		ColorPreferencesItem(
		    T("SameNet fill"), DPI(200), "##PinSameNetFillColor", "pinSameNetFillColor", DPI(150), &colorScheme.pinSameNetFillColor);
		ColorPreferencesItem(
		    T("SameNet text"), DPI(200), "##PinSameNetTextColor", "pinSameNetTextColor", DPI(150), &colorScheme.pinSameNetTextColor);

		ColorPreferencesItem(T("Halo"), DPI(200), "##PinHalo", "pinHaloColor", DPI(150), &colorScheme.pinHaloColor);
		ColorPreferencesItem(T("Net web strands"), DPI(200), "##NetWebStrands", "pinNetWebColor", DPI(150), &colorScheme.pinNetWebColor);
		ColorPreferencesItem(
		    T("Net web (otherside)"), DPI(200), "##NetWebOSStrands", "pinNetWebOSColor", DPI(150), &colorScheme.pinNetWebOSColor);

		ImGui::Dummy(ImVec2(1, DPI(10)));
		ImGui::Text("%s", T("Annotations"));
		ImGui::Separator();
		ColorPreferencesItem(T("Box"), DPI(200), "##AnnBox", "annotationBoxColor", DPI(150), &colorScheme.annotationBoxColor);
		ColorPreferencesItem(T("Stalk"), DPI(200), "##AnnStalk", "annotationStalkColor", DPI(150), &colorScheme.annotationStalkColor);
		ColorPreferencesItem(
		    T("Popup text"), DPI(200), "##AnnPopupText", "annotationPopupTextColor", DPI(150), &colorScheme.annotationPopupTextColor);
		ColorPreferencesItem(T("Popup background"),
		                     DPI(200),
		                     "##AnnPopupBackground",
		                     "annotationPopupBackgroundColor",
		                     DPI(150),
		                     &colorScheme.annotationPopupBackgroundColor);

		ImGui::Dummy(ImVec2(1, DPI(10)));
		ImGui::Text("%s", T("Masks"));
		ImGui::Separator();
		ColorPreferencesItem(T("Pins"), DPI(200), "##MaskPins", "selectedMaskPins", DPI(150), &colorScheme.selectedMaskPins);
		ColorPreferencesItem(T("Parts"), DPI(200), "##MaskParts", "selectedMaskParts", DPI(150), &colorScheme.selectedMaskParts);
		ColorPreferencesItem(T("Outline"), DPI(200), "##MaskOutline", "selectedMaskOutline", DPI(150), &colorScheme.selectedMaskOutline);
		ColorPreferencesItem(T("Boost (Pins)"), DPI(200), "##BoostPins", "orMaskPins", DPI(150), &colorScheme.orMaskPins);
		ColorPreferencesItem(T("Boost (Parts)"), DPI(200), "##BoostParts", "orMaskParts", DPI(150), &colorScheme.orMaskParts);
		ColorPreferencesItem(T("Boost (Outline)"), DPI(200), "##BoostOutline", "orMaskOutline", DPI(150), &colorScheme.orMaskOutline);

		ImGui::Separator();

		if (ImGui::Button(TRID("Done")) || keyBindings.isPressed("CloseDialog")) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	if (shown) {
		ImGui::OpenPopup(TRID("Colour Preferences"));
	}
	//	ImGui::PopStyleColor();
	//
	return m_needsRedraw;
}

} // namespace Preferences
