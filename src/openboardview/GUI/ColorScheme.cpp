#include "ColorScheme.h"

#include <cstdint>

#include "imgui/imgui.h"

uint32_t ColorScheme::byte4swap(uint32_t x) {
	/*
	 * used to convert RGBA -> ABGR etc
	 */
	return (((x & 0x000000ff) << 24) | ((x & 0x0000ff00) << 8) | ((x & 0x00ff0000) >> 8) | ((x & 0xff000000) >> 24));
}

void ColorScheme::ThemeSetStyle(const char *name) {
	ImGuiStyle &style = ImGui::GetStyle();

	// non color-related settings: soft, rounded, roomy
	style.WindowBorderSize  = 0.0f;
	style.ChildBorderSize   = 1.0f;
	style.PopupBorderSize   = 1.0f;
	style.FrameBorderSize   = 0.0f;
	// sizes are in unscaled pixels; at runtime the DPI scale is already baked into the style
	const float k = style.FontScaleDpi > 0 ? style.FontScaleDpi : 1.0f;
	style.WindowRounding    = 10.0f * k;
	style.ChildRounding     = 8.0f * k;
	style.FrameRounding     = 6.0f * k;
	style.PopupRounding     = 8.0f * k;
	style.GrabRounding      = 6.0f * k;
	style.TabRounding       = 6.0f * k;
	style.ScrollbarRounding = 8.0f * k;
	style.ScrollbarSize     = 12.0f * k;
	style.WindowPadding     = ImVec2(12 * k, 10 * k);
	style.FramePadding      = ImVec2(9 * k, 5 * k);
	style.ItemSpacing       = ImVec2(8 * k, 7 * k);
	style.ItemInnerSpacing  = ImVec2(6 * k, 5 * k);
	style.CellPadding       = ImVec2(6 * k, 4 * k);
	style.GrabMinSize       = 12.0f * k;
	style.WindowTitleAlign  = ImVec2(0.02f, 0.5f);
	style.SeparatorTextBorderSize = 1.0f;

	ImVec4 *c = style.Colors;
	auto rgb  = [](int hex, float a) { return ImVec4(((hex >> 16) & 255) / 255.0f, ((hex >> 8) & 255) / 255.0f, (hex & 255) / 255.0f, a); };

	if (strcmp(name, "dark") == 0) {
		// UI: slate greys with a calm blue accent
		c[ImGuiCol_Text]                  = rgb(0xe6e8eb, 1);
		c[ImGuiCol_TextDisabled]          = rgb(0x8b929b, 1);
		c[ImGuiCol_WindowBg]              = rgb(0x1e2227, 1);
		c[ImGuiCol_ChildBg]               = rgb(0x262b31, 0.55f);
		c[ImGuiCol_PopupBg]               = rgb(0x23282e, 0.98f);
		c[ImGuiCol_Border]                = rgb(0x3a414a, 0.9f);
		c[ImGuiCol_BorderShadow]          = rgb(0x000000, 0);
		c[ImGuiCol_FrameBg]               = rgb(0x2c323a, 1);
		c[ImGuiCol_FrameBgHovered]        = rgb(0x353c45, 1);
		c[ImGuiCol_FrameBgActive]         = rgb(0x3d4550, 1);
		c[ImGuiCol_TitleBg]               = rgb(0x1a1d21, 1);
		c[ImGuiCol_TitleBgActive]         = rgb(0x22272d, 1);
		c[ImGuiCol_TitleBgCollapsed]      = rgb(0x1a1d21, 0.8f);
		c[ImGuiCol_MenuBarBg]             = rgb(0x1a1d21, 1);
		c[ImGuiCol_ScrollbarBg]           = rgb(0x1e2227, 0);
		c[ImGuiCol_ScrollbarGrab]         = rgb(0x3a414a, 1);
		c[ImGuiCol_ScrollbarGrabHovered]  = rgb(0x48505b, 1);
		c[ImGuiCol_ScrollbarGrabActive]   = rgb(0x56606c, 1);
		c[ImGuiCol_CheckMark]             = rgb(0x6cb6ff, 1);
		c[ImGuiCol_CheckboxSelectedBg]    = rgb(0x2c323a, 1);
		c[ImGuiCol_SliderGrab]            = rgb(0x5aa2e8, 1);
		c[ImGuiCol_SliderGrabActive]      = rgb(0x7bb8f2, 1);
		c[ImGuiCol_Button]                = rgb(0x323943, 1);
		c[ImGuiCol_ButtonHovered]         = rgb(0x3e4753, 1);
		c[ImGuiCol_ButtonActive]          = rgb(0x4a5563, 1);
		c[ImGuiCol_Header]                = rgb(0x3b6ea5, 0.45f);
		c[ImGuiCol_HeaderHovered]         = rgb(0x3b6ea5, 0.65f);
		c[ImGuiCol_HeaderActive]          = rgb(0x3b6ea5, 0.85f);
		c[ImGuiCol_Separator]             = rgb(0x3a414a, 1);
		c[ImGuiCol_SeparatorHovered]      = rgb(0x5aa2e8, 0.8f);
		c[ImGuiCol_SeparatorActive]       = rgb(0x5aa2e8, 1);
		c[ImGuiCol_ResizeGrip]            = rgb(0x5aa2e8, 0.2f);
		c[ImGuiCol_ResizeGripHovered]     = rgb(0x5aa2e8, 0.6f);
		c[ImGuiCol_ResizeGripActive]      = rgb(0x5aa2e8, 0.9f);
		c[ImGuiCol_Tab]                   = rgb(0x2a3038, 1);
		c[ImGuiCol_TabHovered]            = rgb(0x3b6ea5, 0.8f);
		c[ImGuiCol_TabSelected]           = rgb(0x34608f, 1);
		c[ImGuiCol_TabSelectedOverline]   = rgb(0x6cb6ff, 1);
		c[ImGuiCol_TabDimmed]             = rgb(0x24292f, 1);
		c[ImGuiCol_TabDimmedSelected]     = rgb(0x2e4b6b, 1);
		c[ImGuiCol_PlotLines]             = rgb(0xe6e8eb, 1);
		c[ImGuiCol_PlotLinesHovered]      = rgb(0xffb454, 1);
		c[ImGuiCol_PlotHistogram]         = rgb(0x5aa2e8, 1);
		c[ImGuiCol_PlotHistogramHovered]  = rgb(0x7bb8f2, 1);
		c[ImGuiCol_TableHeaderBg]         = rgb(0x2a3038, 1);
		c[ImGuiCol_TableBorderStrong]     = rgb(0x3a414a, 1);
		c[ImGuiCol_TableBorderLight]      = rgb(0x30363e, 1);
		c[ImGuiCol_TableRowBg]            = rgb(0x000000, 0);
		c[ImGuiCol_TableRowBgAlt]         = rgb(0xffffff, 0.03f);
		c[ImGuiCol_TextSelectedBg]        = rgb(0x3b6ea5, 0.45f);
		c[ImGuiCol_DragDropTarget]        = rgb(0xffb454, 0.9f);
		c[ImGuiCol_NavCursor]             = rgb(0x6cb6ff, 1);
		c[ImGuiCol_ModalWindowDimBg]      = rgb(0x000000, 0.45f);
 // Background of checkbox, radio button, plot, slider, text input

		this->backgroundColor          = byte4swap(0x15181cff);
		this->boardFillColor           = byte4swap(0x23282eff);
		this->boardOutlineColor        = byte4swap(0x8a94a0ff);
		this->partHullColor            = byte4swap(0x80808080);
		this->partOutlineColor         = byte4swap(0x8a94a0ff);
		this->partFillColor            = byte4swap(0x111111ff);
		this->partTextColor            = byte4swap(0x80808080);
		this->partHighlightedColor     = byte4swap(0xffffffff);
		this->partHighlightedFillColor = byte4swap(0x333333ff);
		this->partHighlightedTextColor            = byte4swap(0x000000ff);
		this->partHighlightedTextBackgroundColor  = byte4swap(0xcccc22ff);
		this->pinDefaultColor          = byte4swap(0x5aa2e8ff);
		this->pinDefaultTextColor      = byte4swap(0xccccccff);
		this->pinTextBackgroundColor   = byte4swap(0xffffff80);
		this->pinGroundColor           = byte4swap(0x7b6cd9ff);
		this->pinNotConnectedColor     = byte4swap(0xaaaaaaff);
		this->pinTestPadColor          = byte4swap(0x888888ff);
		this->pinTestPadFillColor      = byte4swap(0x6c5b1fff);
		this->pinA1PadColor            = byte4swap(0xdd0000ff);

		this->pinSelectedColor     = byte4swap(0x00ff00ff);
		this->pinSelectedFillColor = byte4swap(0x8888ffff);
		this->pinSelectedTextColor = byte4swap(0xffffffff);

		this->pinSameNetColor     = byte4swap(0x0000ffff);
		this->pinSameNetFillColor = byte4swap(0x9999ffff);
		this->pinSameNetTextColor = byte4swap(0x111111ff);

		this->pinHaloColor     = byte4swap(0xffffff88);
		this->pinNetWebColor   = byte4swap(0xff888888);
		this->pinNetWebOSColor = byte4swap(0x8888ff88);

		this->annotationPartAliasColor       = byte4swap(0xffff00ff);
		this->annotationBoxColor             = byte4swap(0xcccc88ff);
		this->annotationStalkColor           = byte4swap(0xaaaaaaff);
		this->annotationPopupBackgroundColor = byte4swap(0x888888ff);
		this->annotationPopupTextColor       = byte4swap(0xffffffff);

		this->selectedMaskPins    = byte4swap(0xffffffff);
		this->selectedMaskParts   = byte4swap(0xffffffff);
		this->selectedMaskOutline = byte4swap(0xffffffff);

		this->orMaskPins    = byte4swap(0x0);
		this->orMaskParts   = byte4swap(0x0);
		this->orMaskOutline = byte4swap(0x0);

	} else {
		// light theme
		// UI: soft off-white with the same blue accent
		c[ImGuiCol_Text]                  = rgb(0x1f2328, 1);
		c[ImGuiCol_TextDisabled]          = rgb(0x7a828c, 1);
		c[ImGuiCol_WindowBg]              = rgb(0xf4f5f7, 1);
		c[ImGuiCol_ChildBg]               = rgb(0xffffff, 0.6f);
		c[ImGuiCol_PopupBg]               = rgb(0xffffff, 0.98f);
		c[ImGuiCol_Border]                = rgb(0xd5d9df, 1);
		c[ImGuiCol_BorderShadow]          = rgb(0x000000, 0);
		c[ImGuiCol_FrameBg]               = rgb(0xe4e8ee, 1);
		c[ImGuiCol_FrameBgHovered]        = rgb(0xd9dfe7, 1);
		c[ImGuiCol_FrameBgActive]         = rgb(0xcdd5df, 1);
		c[ImGuiCol_TitleBg]               = rgb(0xe8eaee, 1);
		c[ImGuiCol_TitleBgActive]         = rgb(0xdfe3e9, 1);
		c[ImGuiCol_TitleBgCollapsed]      = rgb(0xe8eaee, 0.8f);
		c[ImGuiCol_MenuBarBg]             = rgb(0xeceef1, 1);
		c[ImGuiCol_ScrollbarBg]           = rgb(0xf4f5f7, 0);
		c[ImGuiCol_ScrollbarGrab]         = rgb(0xc9ced6, 1);
		c[ImGuiCol_ScrollbarGrabHovered]  = rgb(0xb5bcc6, 1);
		c[ImGuiCol_ScrollbarGrabActive]   = rgb(0xa1a9b5, 1);
		c[ImGuiCol_CheckMark]             = rgb(0x2f74c0, 1);
		c[ImGuiCol_CheckboxSelectedBg]    = rgb(0xffffff, 1);
		c[ImGuiCol_SliderGrab]            = rgb(0x2f74c0, 1);
		c[ImGuiCol_SliderGrabActive]      = rgb(0x235a96, 1);
		c[ImGuiCol_Button]                = rgb(0xe3e7ec, 1);
		c[ImGuiCol_ButtonHovered]         = rgb(0xd6dce3, 1);
		c[ImGuiCol_ButtonActive]          = rgb(0xc7cfd9, 1);
		c[ImGuiCol_Header]                = rgb(0x2f74c0, 0.18f);
		c[ImGuiCol_HeaderHovered]         = rgb(0x2f74c0, 0.30f);
		c[ImGuiCol_HeaderActive]          = rgb(0x2f74c0, 0.42f);
		c[ImGuiCol_Separator]             = rgb(0xd5d9df, 1);
		c[ImGuiCol_SeparatorHovered]      = rgb(0x2f74c0, 0.7f);
		c[ImGuiCol_SeparatorActive]       = rgb(0x2f74c0, 1);
		c[ImGuiCol_ResizeGrip]            = rgb(0x2f74c0, 0.15f);
		c[ImGuiCol_ResizeGripHovered]     = rgb(0x2f74c0, 0.5f);
		c[ImGuiCol_ResizeGripActive]      = rgb(0x2f74c0, 0.8f);
		c[ImGuiCol_Tab]                   = rgb(0xe3e7ec, 1);
		c[ImGuiCol_TabHovered]            = rgb(0xcfe0f3, 1);
		c[ImGuiCol_TabSelected]           = rgb(0xffffff, 1);
		c[ImGuiCol_TabSelectedOverline]   = rgb(0x2f74c0, 1);
		c[ImGuiCol_TabDimmed]             = rgb(0xe8eaee, 1);
		c[ImGuiCol_TabDimmedSelected]     = rgb(0xf4f5f7, 1);
		c[ImGuiCol_PlotLines]             = rgb(0x1f2328, 1);
		c[ImGuiCol_PlotLinesHovered]      = rgb(0xd9822b, 1);
		c[ImGuiCol_PlotHistogram]         = rgb(0x2f74c0, 1);
		c[ImGuiCol_PlotHistogramHovered]  = rgb(0x235a96, 1);
		c[ImGuiCol_TableHeaderBg]         = rgb(0xe8eaee, 1);
		c[ImGuiCol_TableBorderStrong]     = rgb(0xd5d9df, 1);
		c[ImGuiCol_TableBorderLight]      = rgb(0xe3e7ec, 1);
		c[ImGuiCol_TableRowBg]            = rgb(0x000000, 0);
		c[ImGuiCol_TableRowBgAlt]         = rgb(0x000000, 0.025f);
		c[ImGuiCol_TextSelectedBg]        = rgb(0x2f74c0, 0.25f);
		c[ImGuiCol_DragDropTarget]        = rgb(0xd9822b, 0.9f);
		c[ImGuiCol_NavCursor]             = rgb(0x2f74c0, 1);
		c[ImGuiCol_ModalWindowDimBg]      = rgb(0x000000, 0.25f);


		this->backgroundColor          = byte4swap(0xffffffff);
		this->boardFillColor           = byte4swap(0xddddddff);
		this->partHullColor            = byte4swap(0x80808080);
		this->partOutlineColor         = byte4swap(0x444444ff);
		this->partFillColor            = byte4swap(0xffffff77);
		this->partTextColor            = byte4swap(0x80808080);
		this->partHighlightedColor     = byte4swap(0xff0000ff);
		this->partHighlightedFillColor = byte4swap(0xf0f0f0ff);
		this->partHighlightedTextColor            = byte4swap(0xff3030ff);
		this->partHighlightedTextBackgroundColor  = byte4swap(0xffff00ff);
		this->boardOutlineColor        = byte4swap(0x444444ff);
		this->pinDefaultColor          = byte4swap(0x22aa33ff);
		this->pinDefaultTextColor      = byte4swap(0x666688ff);
		this->pinTextBackgroundColor   = byte4swap(0xffffff80);
		this->pinGroundColor           = byte4swap(0x2222aaff);
		this->pinNotConnectedColor     = byte4swap(0xaaaaaaff);
		this->pinTestPadColor          = byte4swap(0x888888ff);
		this->pinTestPadFillColor      = byte4swap(0xd6c68dff);
		this->pinA1PadColor            = byte4swap(0xdd0000ff);

		this->pinSelectedColor     = byte4swap(0x00000000);
		this->pinSelectedFillColor = byte4swap(0x8888ffff);
		this->pinSelectedTextColor = byte4swap(0xffffffff);

		this->pinSameNetColor     = byte4swap(0x888888ff);
		this->pinSameNetFillColor = byte4swap(0x9999ffff);
		this->pinSameNetTextColor = byte4swap(0x111111ff);

		this->pinHaloColor     = byte4swap(0x22FF2288);
		this->pinNetWebColor   = byte4swap(0xff0000aa);
		this->pinNetWebOSColor = byte4swap(0x0000ff33);

		this->annotationPartAliasColor       = byte4swap(0xffff00ff);
		this->annotationBoxColor             = byte4swap(0xff0000aa);
		this->annotationStalkColor           = byte4swap(0x000000ff);
		this->annotationPopupBackgroundColor = byte4swap(0xeeeeeeff);
		this->annotationPopupTextColor       = byte4swap(0x000000ff);

		this->selectedMaskPins    = byte4swap(0xffffffff);
		this->selectedMaskParts   = byte4swap(0xffffffff);
		this->selectedMaskOutline = byte4swap(0xffffffff);

		this->orMaskPins    = byte4swap(0x0);
		this->orMaskParts   = byte4swap(0x0);
		this->orMaskOutline = byte4swap(0x0);
	}
}

void ColorScheme::readFromConfig(Confparse &obvconfig) {
	const char *v = obvconfig.ParseStr("colorTheme", "dark");
	ThemeSetStyle(v);

	/*
	 * Colours in ImGui can be represented as a 4-byte packed uint32_t as ABGR
	 * but most humans are more accustomed to RBGA, so for the sake of readability
	 * we use the human-readable version but swap the ordering around when
	 * it comes to assigning the actual colour to ImGui.
	 */

	/*
	 * XRayBlue theme
	 */

	this->backgroundColor = byte4swap(obvconfig.ParseHex("backgroundColor", byte4swap(this->backgroundColor)));
	this->boardFillColor  = byte4swap(obvconfig.ParseHex("boardFillColor", byte4swap(this->boardFillColor)));

	this->partHullColor        = byte4swap(obvconfig.ParseHex("partHullColor", byte4swap(this->partHullColor)));
	this->partOutlineColor     = byte4swap(obvconfig.ParseHex("partOutlineColor", byte4swap(this->partOutlineColor)));
	this->partFillColor        = byte4swap(obvconfig.ParseHex("partFillColor", byte4swap(this->partFillColor)));
	this->partTextColor = byte4swap(obvconfig.ParseHex("partTextColor", byte4swap(this->partTextColor)));
	this->partHighlightedColor = byte4swap(obvconfig.ParseHex("partHighlightedColor", byte4swap(this->partHighlightedColor)));
	this->partHighlightedFillColor =
	    byte4swap(obvconfig.ParseHex("partHighlightedFillColor", byte4swap(this->partHighlightedFillColor)));
	this->partHighlightedTextColor = byte4swap(obvconfig.ParseHex("partHighlightedTextColor", byte4swap(this->partHighlightedTextColor)));
	this->partHighlightedTextBackgroundColor =
	    byte4swap(obvconfig.ParseHex("partHighlightedTextBackgroundColor", byte4swap(this->partHighlightedTextBackgroundColor)));
	this->boardOutlineColor    = byte4swap(obvconfig.ParseHex("boardOutlineColor", byte4swap(this->boardOutlineColor)));
	this->pinDefaultColor      = byte4swap(obvconfig.ParseHex("pinDefaultColor", byte4swap(this->pinDefaultColor)));
	this->pinDefaultTextColor  = byte4swap(obvconfig.ParseHex("pinDefaultTextColor", byte4swap(this->pinDefaultTextColor)));
	this->pinTextBackgroundColor  = byte4swap(obvconfig.ParseHex("pinTextBackgroundColor", byte4swap(this->pinTextBackgroundColor)));
	this->pinGroundColor       = byte4swap(obvconfig.ParseHex("pinGroundColor", byte4swap(this->pinGroundColor)));
	this->pinNotConnectedColor = byte4swap(obvconfig.ParseHex("pinNotConnectedColor", byte4swap(this->pinNotConnectedColor)));
	this->pinTestPadColor      = byte4swap(obvconfig.ParseHex("pinTestPadColor", byte4swap(this->pinTestPadColor)));
	this->pinTestPadFillColor  = byte4swap(obvconfig.ParseHex("pinTestPadFillColor", byte4swap(this->pinTestPadFillColor)));
	this->pinA1PadColor        = byte4swap(obvconfig.ParseHex("pinA1PadColor", byte4swap(this->pinA1PadColor)));

	this->pinSelectedTextColor = byte4swap(obvconfig.ParseHex("pinSelectedTextColor", byte4swap(this->pinSelectedTextColor)));
	this->pinSelectedFillColor = byte4swap(obvconfig.ParseHex("pinSelectedFillColor", byte4swap(this->pinSelectedFillColor)));
	this->pinSelectedColor     = byte4swap(obvconfig.ParseHex("pinSelectedColor", byte4swap(this->pinSelectedColor)));

	this->pinSameNetTextColor = byte4swap(obvconfig.ParseHex("pinSameNetTextColor", byte4swap(this->pinSameNetTextColor)));
	this->pinSameNetFillColor = byte4swap(obvconfig.ParseHex("pinSameNetFillColor", byte4swap(this->pinSameNetFillColor)));
	this->pinSameNetColor     = byte4swap(obvconfig.ParseHex("pinSameNetColor", byte4swap(this->pinSameNetColor)));

	this->pinHaloColor   = byte4swap(obvconfig.ParseHex("pinHaloColor", byte4swap(this->pinHaloColor)));
	this->pinNetWebColor = byte4swap(obvconfig.ParseHex("pinNetWebColor", byte4swap(this->pinNetWebColor)));

	this->annotationPartAliasColor =
	    byte4swap(obvconfig.ParseHex("annotationPartAliasColor", byte4swap(this->annotationPartAliasColor)));
	this->annotationBoxColor   = byte4swap(obvconfig.ParseHex("annotationBoxColor", byte4swap(this->annotationBoxColor)));
	this->annotationStalkColor = byte4swap(obvconfig.ParseHex("annotationStalkColor", byte4swap(this->annotationStalkColor)));
	this->annotationPopupBackgroundColor =
	    byte4swap(obvconfig.ParseHex("annotationPopupBackgroundColor", byte4swap(this->annotationPopupBackgroundColor)));
	this->annotationPopupTextColor =
	    byte4swap(obvconfig.ParseHex("annotationPopupTextColor", byte4swap(this->annotationPopupTextColor)));

	this->selectedMaskPins    = byte4swap(obvconfig.ParseHex("selectedMaskPins", byte4swap(this->selectedMaskPins)));
	this->selectedMaskParts   = byte4swap(obvconfig.ParseHex("selectedMaskParts", byte4swap(this->selectedMaskParts)));
	this->selectedMaskOutline = byte4swap(obvconfig.ParseHex("selectedMaskOutline", byte4swap(this->selectedMaskOutline)));

	this->orMaskPins    = byte4swap(obvconfig.ParseHex("orMaskPins", byte4swap(this->orMaskPins)));
	this->orMaskParts   = byte4swap(obvconfig.ParseHex("orMaskParts", byte4swap(this->orMaskParts)));
	this->orMaskOutline = byte4swap(obvconfig.ParseHex("orMaskOutline", byte4swap(this->orMaskOutline)));
}

void ColorScheme::writeToConfig(Confparse &obvconfig) {
	obvconfig.WriteHex("backgroundColor", byte4swap(this->backgroundColor));
	obvconfig.WriteHex("boardFillColor", byte4swap(this->boardFillColor));
	obvconfig.WriteHex("boardOutlineColor", byte4swap(this->boardOutlineColor));
	obvconfig.WriteHex("partOutlineColor", byte4swap(this->partOutlineColor));
	obvconfig.WriteHex("partHullColor", byte4swap(this->partHullColor));
	obvconfig.WriteHex("partFillColor", byte4swap(this->partFillColor));
	obvconfig.WriteHex("partTextColor", byte4swap(this->partTextColor));
	obvconfig.WriteHex("partHighlightedColor", byte4swap(this->partHighlightedColor));
	obvconfig.WriteHex("partHighlightedFillColor", byte4swap(this->partHighlightedFillColor));
	obvconfig.WriteHex("partHighlightedTextColor", byte4swap(this->partHighlightedTextColor));
	obvconfig.WriteHex("partHighlightedTextBackgroundColor", byte4swap(this->partHighlightedTextBackgroundColor));
	obvconfig.WriteHex("pinDefaultColor", byte4swap(this->pinDefaultColor));
	obvconfig.WriteHex("pinDefaultTextColor", byte4swap(this->pinDefaultTextColor));
	obvconfig.WriteHex("pinTextBackgroundColor", byte4swap(this->pinTextBackgroundColor));
	obvconfig.WriteHex("pinGroundColor", byte4swap(this->pinGroundColor));
	obvconfig.WriteHex("pinNotConnectedColor", byte4swap(this->pinNotConnectedColor));
	obvconfig.WriteHex("pinTestPadColor", byte4swap(this->pinTestPadColor));
	obvconfig.WriteHex("pinTestPadFillColor", byte4swap(this->pinTestPadFillColor));
	obvconfig.WriteHex("pinA1PadColor", byte4swap(this->pinA1PadColor));
	obvconfig.WriteHex("pinSelectedColor", byte4swap(this->pinSelectedColor));
	obvconfig.WriteHex("pinSelectedTextColor", byte4swap(this->pinSelectedTextColor));
	obvconfig.WriteHex("pinSelectedFillColor", byte4swap(this->pinSelectedFillColor));
	obvconfig.WriteHex("pinSameNetColor", byte4swap(this->pinSameNetColor));
	obvconfig.WriteHex("pinSameNetTextColor", byte4swap(this->pinSameNetTextColor));
	obvconfig.WriteHex("pinSameNetFillColor", byte4swap(this->pinSameNetFillColor));
	obvconfig.WriteHex("pinHaloColor", byte4swap(this->pinHaloColor));
	obvconfig.WriteHex("pinNetWebColor", byte4swap(this->pinNetWebColor));
	obvconfig.WriteHex("pinNetWebOSColor", byte4swap(this->pinNetWebOSColor));
	obvconfig.WriteHex("annotationPopupTextColor", byte4swap(this->annotationPopupTextColor));
	obvconfig.WriteHex("annotationPopupBackgroundColor", byte4swap(this->annotationPopupBackgroundColor));
	obvconfig.WriteHex("annotationBoxColor", byte4swap(this->annotationBoxColor));
	obvconfig.WriteHex("annotationStalkColor", byte4swap(this->annotationStalkColor));
	obvconfig.WriteHex("selectedMaskOutline", byte4swap(this->selectedMaskOutline));
	obvconfig.WriteHex("selectedMaskParts", byte4swap(this->selectedMaskParts));
	obvconfig.WriteHex("selectedMaskPins", byte4swap(this->selectedMaskPins));
	obvconfig.WriteHex("orMaskPins", byte4swap(this->orMaskPins));
	obvconfig.WriteHex("orMaskParts", byte4swap(this->orMaskParts));
	obvconfig.WriteHex("orMaskOutline", byte4swap(this->orMaskOutline));
}
