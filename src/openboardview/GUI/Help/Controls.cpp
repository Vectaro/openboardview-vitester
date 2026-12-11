#include "Controls.h"

#include <string>

#include "imgui/imgui.h"

#include "GUI/DPI.h"
#include "version.h"
#include "Tester/Lang.h"
using Tester::T;
using Tester::TRID;

namespace Help {

Controls::Controls(KeyBindings &keybindings) : keybindings(keybindings) {
}

void Controls::menuItem() {
	if (ImGui::MenuItem(TRID("Controls"))) {
		shown = true;
	}
}

void Controls::render() {
	bool p_open = true;
	auto &io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), 0, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(DPI(540), 0.0f));
	if (ImGui::BeginPopupModal(TRID("Controls"), &p_open)) {
		shown = false;

		ImGui::Text("%s", T("Keyboard controls"));
		ImGui::Separator();

		if (ImGui::BeginTable("KeyboardControls", 2, ImGuiTableFlags_BordersInnerV)) {
			ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed); // size according to content
			ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed); // size according to content

			for (auto &desc : keybindings.descriptions) {
				ImGui::TableNextRow();
				if (desc.second.empty()) {
					ImGui::TableSetColumnIndex(0);
					ImGui::Dummy(ImVec2(0.0f, DPI(5)));
					ImGui::TableSetColumnIndex(1);
					ImGui::Dummy(ImVec2(0.0f, DPI(5)));
				} else {
					ImGui::TableSetColumnIndex(0);
					ImGui::TextUnformatted(T(desc.second.c_str()));
					ImGui::TableSetColumnIndex(1);
					ImGui::TextUnformatted(keybindings.getKeyNames(desc.first).c_str());
				}
			}
			ImGui::EndTable();
		}
		ImGui::Separator();
		ImGui::Text("%s", T("Mouse controls"));
		ImGui::Separator();

		if (ImGui::BeginTable("MouseControls", 2, ImGuiTableFlags_BordersInnerV)) {
			ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed); // size according to content
			ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed); // size according to content

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s", T("Highlight pins on network"));
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", T("Click (on pin)"));

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s", T("Move board"));
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", T("Click and drag"));

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s", T("Zoom (CTRL for finer steps)"));
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", T("Scroll"));

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s", T("Flip board"));
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", T("Middle click"));

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("%s", T("Annotations menu"));
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", T("Right click"));

			ImGui::EndTable();
		}

		if (ImGui::Button(TRID("Close")) || keybindings.isPressed("CloseDialog")) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}

	if (shown) {
		ImGui::OpenPopup(TRID("Controls"));
	}
}

} // namespace Help
