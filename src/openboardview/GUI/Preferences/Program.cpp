#include "BoardView.h"

#include <string>
#include <vector>

#include "Program.h"

#include "imgui/imgui.h"

#include "GUI/DPI.h"
#include "GUI/Fonts.h"
#include "GUI/widgets.h"
#include "Tester/Lang.h"
using Tester::T;
using Tester::TRID;

namespace Preferences {

Program::Program(KeyBindings &keybindings, Confparse &obvconfig, Config &config, BoardView &boardView)
	: keybindings(keybindings), obvconfig(obvconfig), config(config), boardView(boardView) {
}

void Program::menuItem() {
	if (ImGui::MenuItem(TRID("Program Preferences"))) {
		// Make a copy to be able to restore if cancelled
		configCopy = config;
		shown = true;
	}
}

void Program::render() {
	bool p_open = true;
	auto &io = ImGui::GetIO();
	ImGuiStyle &style = ImGui::GetStyle();

	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), 0, ImVec2(0.5f, 0.5f));
	if (ImGui::BeginPopupModal(TRID("Program Preferences"), &p_open, ImGuiWindowFlags_AlwaysAutoResize)) {
		shown = false;
		wasOpen = true;

		int t;

		t = config.windowX;
		RightAlignedText(T("Window width"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputInt(TRID("##windowX"), &t)) {
			if (t > 400) config.windowX = t;
		}

		t = config.windowY;
		RightAlignedText(T("Window height"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputInt(TRID("##windowY"), &t)) {
			if (t > 320) config.windowY = t;
		}

		std::vector<char> newFont(config.fontName.c_str(), config.fontName.c_str() + config.fontName.size() + 1); // Copy string data + '\0' char
		if (newFont.size() < 256)                                          // reserve space for new font name
			newFont.resize(256, '\0');                                     // Max font name length is 255 characters
		RightAlignedText(T("Font name"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputText(TRID("##fontName"), newFont.data(), newFont.size())) {
			config.fontName = newFont.data();
			boardView.reloadFonts = true;
		}

		t = config.fontSize;
		RightAlignedText(T("Font size"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputInt(TRID("##fontSize"), &t)) {
			if (t < 8) {
				t = 8;
			} else if (t > Fonts::MAX_FONT_SIZE) { // 50 is a value that hopefully should not break with too many fonts and 1024x1024 texture limits
				t = Fonts::MAX_FONT_SIZE;
			}
			config.fontSize = t;
		}

		t = config.dpi;
		RightAlignedText(T("Screen DPI"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputInt(TRID("##dpi"), &t)) {
			if ((t > 25) && (t < 600)) {
				config.dpi = t;
				setDPI(t);
			}
		}

#ifdef _WIN32
		ImGui::Separator();

		RightAlignedText(T("PDF software executable"), DPI(250));
		ImGui::SameLine();

		std::vector<char> newpdfSoftwarePath(config.pdfSoftwarePath.c_str(), config.pdfSoftwarePath.c_str() + config.pdfSoftwarePath.size() + 1); // Copy string data + '\0' char
		if (newpdfSoftwarePath.size() < 32768) // reserve space for new path
			newpdfSoftwarePath.resize(32768, '\0'); // Max path length is 32768 characters
		if (ImGui::InputText(TRID("##pdfSoftwarePath"), newpdfSoftwarePath.data(), newpdfSoftwarePath.size())) {
			config.pdfSoftwarePath = newpdfSoftwarePath.data();
		}
		ImGui::SameLine();
		if (ImGui::Button(TRID("Browse##pdfSoftwarePath"))) {
			auto path = show_file_picker();
			if (!path.empty()) {
				config.pdfSoftwarePath = path.string();
			}
		}
#endif

		ImGui::Separator();


		t = config.zoomFactor * 10;
		RightAlignedText(T("Zoom step"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputInt(TRID("##zoomStep"), &t)) {
			config.zoomFactor = t / 10.0f;
		}

		RightAlignedText(T("Zoom modifier"), DPI(250));
		ImGui::SameLine();
		ImGui::InputInt(TRID("##zoomModifier"), &config.zoomModifier);

		RightAlignedText(T("Show info panel"), DPI(250));
		ImGui::SameLine();
		ImGui::Checkbox(TRID("##showInfoPanel"), &config.showInfoPanel);

		RightAlignedText(T("Info panel zoom"), DPI(250));
		ImGui::SameLine();
		if (ImGui::InputFloat(TRID("##partZoomScaleOutFactor"), &config.partZoomScaleOutFactor)) {
			if (config.partZoomScaleOutFactor < 1.1) config.partZoomScaleOutFactor = 1.1;
		}

		RightAlignedText(T("Center/zoom search results"), DPI(250));
		ImGui::SameLine();
		ImGui::Checkbox(TRID("##centerZoomSearchResults"), &config.centerZoomSearchResults);

		RightAlignedText(T("Panning step"), DPI(250));
		ImGui::SameLine();
		ImGui::InputInt(TRID("##panningStep"), &config.panFactor);

		RightAlignedText(T("Pan modifier"), DPI(250));
		ImGui::SameLine();
		ImGui::InputInt(TRID("##panModifier"), &config.panModifier);

		RightAlignedText(T("Flip mode"), DPI(250));
		ImGui::SameLine();
		ImGui::RadioButton(TRID("Viewport"), &config.flipMode, 0);
		ImGui::SameLine();
		ImGui::RadioButton(TRID("Mouse"), &config.flipMode, 1);

		RightAlignedText(T("Show FPS"), DPI(250));
		ImGui::SameLine();
		ImGui::Checkbox(TRID("##showFPS"), &config.showFPS);

		ImGui::SameLine();
		RightAlignedText(T("Slow CPU"), DPI(150));
		ImGui::SameLine();
		if (ImGui::Checkbox(TRID("##slowCPU"), &config.slowCPU)) {
			style.AntiAliasedLines = !config.slowCPU;
			style.AntiAliasedFill  = !config.slowCPU;
		}

		ImGui::Separator();

		boardAppearance.render();

		ImGui::Separator();
		{
			char keybuf[1024];
			int i;
			ImGui::Text("%s", T("FZ Key"));
			ImGui::SameLine();
			for (i = 0; i < 44; i++) {
				sprintf(keybuf + (i * 12),
				        "0x%08lx%s",
				        (long unsigned int)config.FZKey[i],
				        (i != 43) ? ((i + 1) % 4 ? "  " : "\r\n")
				                  : ""); // yes, a nested inline-if-else. add \r\n after every 4 values, except if the last
			}
			if (ImGui::InputTextMultiline(
			        "##fzkey", keybuf, sizeof(keybuf), ImVec2(DPI(450), ImGui::GetTextLineHeight() * 12.5), 0, NULL, keybuf)) {

				// Strip the line breaks out.
				char *c = keybuf;
				while (*c) {
					if ((*c == '\r') || (*c == '\n')) *c = ' ';
					c++;
				}
				config.SetFZKey(keybuf);
			}
		}

		ImGui::Separator();
		{
			char caekeybuf[1024];
			int i;
			ImGui::Text("%s", T("CAE Key"));
			ImGui::SameLine();
			for (i = 0; i < 44; i++) {
				sprintf(caekeybuf + (i * 12),
				        "0x%08lx%s",
				        (long unsigned int)config.CAEKey[i],
				        (i != 43) ? ((i + 1) % 4 ? "  " : "\r\n")
				                  : ""); // yes, a nested inline-if-else. add \r\n after every 4 values, except if the last
			}
			if (ImGui::InputTextMultiline(
			        "##caekey", caekeybuf, sizeof(caekeybuf), ImVec2(DPI(450), ImGui::GetTextLineHeight() * 12.5), 0, NULL, caekeybuf)) {

				// Strip the line breaks out.
				char *c = caekeybuf;
				while (*c) {
					if ((*c == '\r') || (*c == '\n')) *c = ' ';
					c++;
				}
				config.SetCAEKey(caekeybuf);
			}
		}

		ImGui::Separator();
		ImGui::Text("%s", T("XZZ PCB Key"));
		ImGui::SameLine();

		std::vector<char> newXZZPCBKey(config.XZZPCBKeyStr.c_str(), config.XZZPCBKeyStr.c_str() + config.XZZPCBKeyStr.size() + 1); // Copy string data + '\0' char
		if (newXZZPCBKey.size() < 19) // reserve space for new key
			newXZZPCBKey.resize(19, '\0'); // Max string length is 18 (2 chars fo 0x prefix, 16 hex chars) + 1 nul char
		if (ImGui::InputText(TRID("##XZZPCBKey"), newXZZPCBKey.data(), newXZZPCBKey.size())) {
			config.SetXZZPCBKey(newXZZPCBKey.data());
		}

		ImGui::Separator();

		if (ImGui::Button(TRID("Save"))) {
			config.writeToConfig(obvconfig);
			ImGui::CloseCurrentPopup();
			wasOpen = false;
		}
		ImGui::SameLine();
		if (ImGui::Button(TRID("Cancel")) || this->keybindings.isPressed("CloseDialog")) {
			config = configCopy;
			setDPI(config.dpi);
			boardView.reloadFonts = true;
			ImGui::CloseCurrentPopup();
			wasOpen = false;
		}
		ImGui::SameLine();
		if (ImGui::Button(TRID("Reset"))) {
			config = Config{};
		}

		ImGui::EndPopup();
	}

	if (!p_open) { // ImGui tells us the popup is closed
		if (wasOpen) {
			// We need to run this only once when the popup is closed with the popup title bar close button
			// If it was closed with our Save or Cancel button, we already did what we had to do and was_open is already false
			config = configCopy;
			setDPI(config.dpi);
			boardView.reloadFonts = true;
			wasOpen = false;
		}
	}

	if (shown) {
		ImGui::OpenPopup(TRID("Program Preferences"));
	}
}

} // namespace Preferences
