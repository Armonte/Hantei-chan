#ifndef FRAME_DISP_COMMON_H_GUARD
#define FRAME_DISP_COMMON_H_GUARD

#include <imgui.h>
#include "../imgui_utils.h"
#include "../ui/ui_style.h"
#include "../framedata.h"
#include "../framedata_labels.h"
#include "../command_followups.h"
#include <functional>
#include <algorithm>
#include <string>
#include <vector>
#include "../i18n.h"
#include "../ini.h"
#include "../ui/inspector_rows.h"

namespace im = ImGui;

// ============================================================================
// Common Helper Functions for Frame Display UI
// ============================================================================

// Small arrow button that opens a filterable list of the character's patterns
// (issue #57). `extra` adds special values shown above the list (e.g. IF 18's
// 256). Returns true when *value was changed.
struct PatternPickerExtra { int value; const char* label; };
static inline bool PatternPickerButton(const char* id, int* value, FrameData* frameData,
                                       const PatternPickerExtra* extra = nullptr, int extraCount = 0)
{
	if(!frameData) return false;
	bool changed = false;
	im::PushID(id);
	im::SameLine(0, 2.f);
	if(im::ArrowButton("##pick", ImGuiDir_Down)) im::OpenPopup("##patternPicker");
	if(im::IsItemHovered()) im::SetTooltip(TXT("Pick a pattern"));
	if(im::BeginPopup("##patternPicker")) {
		static char filter[64] = "";
		if(im::IsWindowAppearing()) { filter[0] = 0; im::SetKeyboardFocusHere(); }
		im::SetNextItemWidth(ui::Px(300.f));
		im::InputTextWithHint("##filter", "Filter by number or name", filter, sizeof(filter));
		auto matches = [](const std::string& text, const char* f) {
			if(!f[0]) return true;
			std::string a = text, b = f;
			for(auto& c : a) c = (char)tolower((unsigned char)c);
			for(auto& c : b) c = (char)tolower((unsigned char)c);
			return a.find(b) != std::string::npos;
		};
		if(im::BeginChild("##list", ImVec2(ui::Px(420.f), ui::Px(320.f)), ImGuiChildFlags_None)) {
			for(int i = 0; i < extraCount; ++i) {
				char buf[128];
				snprintf(buf, sizeof(buf), "%d: %s", extra[i].value, extra[i].label);
				if(!matches(buf, filter)) continue;
				if(im::Selectable(buf, *value == extra[i].value)) {
					*value = extra[i].value; changed = true; im::CloseCurrentPopup();
				}
			}
			const int count = frameData->get_sequence_count();
			for(int n = 0; n < count; ++n) {
				const std::string name = frameData->GetDecoratedName(n);
				if(!matches(name, filter)) continue;
				const bool selected = *value == n;
				if(im::Selectable(name.c_str(), selected)) {
					*value = n; changed = true; im::CloseCurrentPopup();
				}
				if(selected && im::IsWindowAppearing()) im::SetScrollHereY();
			}
		}
		im::EndChild();
		im::EndPopup();
	}
	im::PopID();
	return changed;
}

// Optional "go to pattern" action (issue #143). The right pane installs it
// around IfDisplay so IF 11/35 command fields can follow the command's pattern.
struct PatternNavigateHook {
	std::function<void(int pattern)> go;
};
inline PatternNavigateHook& CurrentPatternNavigateHook() { static PatternNavigateHook hook; return hook; }

// Small arrow button that opens a filterable list of the loaded command file's
// commands (ID, input, comment, pattern) for a command-ID field (issue #143).
// Nothing is drawn when no command table is loaded. Returns true when *value changed.
static inline bool CommandPickerButton(const char* id, int* value, FrameData* frameData)
{
	if(!frameData || frameData->m_commands.empty()) return false;
	bool changed = false;
	im::PushID(id);
	im::SameLine(0, 2.f);
	if(im::ArrowButton("##cmdpick", ImGuiDir_Down)) im::OpenPopup("##commandPicker");
	if(im::IsItemHovered()) im::SetTooltip("%s", TXT("Pick a command"));
	if(im::BeginPopup("##commandPicker")) {
		static char filter[64] = "";
		if(im::IsWindowAppearing()) { filter[0] = 0; im::SetKeyboardFocusHere(); }
		im::SetNextItemWidth(ui::Px(300.f));
		im::InputTextWithHint("##filter", TXT("Filter by ID, input, comment or pattern"), filter, sizeof(filter));
		auto lower = [](std::string t) { for(auto& c : t) c = (char)tolower((unsigned char)c); return t; };
		const std::string f = lower(filter);
		if(im::BeginChild("##list", ImVec2(ui::Px(520.f), ui::Px(320.f)), ImGuiChildFlags_None)) {
			const int count = frameData->get_sequence_count();
			std::vector<int> seen;
			for(const auto& cmd : frameData->m_commands) {
				if(std::find(seen.begin(), seen.end(), cmd.id) != seen.end()) continue; // later duplicate: unused
				seen.push_back(cmd.id);
				std::string text = std::to_string(cmd.id) + ": " + cmd.input;
				if(!cmd.comment.empty()) text += "  " + cmd.comment;
				if(cmd.pattern >= 0 && cmd.pattern < count) text += "  -> " + frameData->GetDecoratedName(cmd.pattern);
				else if(cmd.pattern >= 0) text += "  -> " + std::to_string(cmd.pattern);
				if(!f.empty() && lower(text).find(f) == std::string::npos) continue;
				const bool selected = *value == cmd.id;
				im::PushID(cmd.id);
				if(im::Selectable(text.c_str(), selected)) {
					*value = cmd.id; changed = true; im::CloseCurrentPopup();
				}
				im::PopID();
				if(selected && im::IsWindowAppearing()) im::SetScrollHereY();
			}
		}
		im::EndChild();
		im::EndPopup();
	}
	im::PopID();
	return changed;
}

// Optional per-record annotation drawer (issue #58). The right pane installs
// it around its EfDisplay/IfDisplay calls; the displays call it right after
// each record's header (so the header is the "last item" for context menus).
struct RecordNoteHook {
	std::function<void(bool isEffect, int index, int type)> draw;
};
inline RecordNoteHook& CurrentRecordNoteHook() { static RecordNoteHook hook; return hook; }

// Helper function for combo with manual entry support
static inline bool ShowComboWithManual(const char* label, int* value, const char* const* items, int itemCount, float comboWidth, float defaultWidth = 75.f) {
	bool changed = false;
	if(comboWidth < 0) comboWidth = defaultWidth*2;
	// Find if current value is in the list
	int selectedIndex = -1;
	int parsedValue;
	for(int i = 0; i < itemCount; i++) {
		// Parse "N: Description" format
		if(sscanf(items[i], "%d:", &parsedValue) == 1) {
			if(parsedValue == *value) {
				selectedIndex = i;
				break;
			}
		}
	}

	// Determine preview text
	const char* preview;
	char customBuffer[64];
	if(selectedIndex >= 0) {
		preview = TXT(items[selectedIndex]);
	} else {
		snprintf(customBuffer, sizeof(customBuffer), TXT("Custom: %d"), *value);
		preview = customBuffer;
	}

	im::SetNextItemWidth(comboWidth);
	if(im::BeginCombo(LBL(label), preview)) {
		// Show all predefined items
		for(int i = 0; i < itemCount; i++) {
			bool selected = (i == selectedIndex);
			if(im::Selectable(TXT(items[i]), selected)) {
				// Parse and set value
				if(sscanf(items[i], "%d:", &parsedValue) == 1) {
					*value = parsedValue;
					changed = true;
				}
			}
			if(selected)
				im::SetItemDefaultFocus();
		}

		// Add manual entry option
		im::Separator();
		im::SetNextItemWidth(defaultWidth);
		if(im::InputInt(LBL("Custom value"), value, 0, 0)) {
			changed = true;
		}

		im::EndCombo();
	}
	return changed;

	// Show visual indicator for custom values
	if(selectedIndex < 0) {
		im::SameLine();
		im::TextColored(ImVec4(1.0f, 0.7f, 0.0f, 1.0f), "⚠");
		if(im::IsItemHovered()) {
			Tooltip("Using undocumented value");
		}
	}
}

// Placeholder for hit vector table display (currently unused)
inline void HitVectorDisplay()
{
	if (im::BeginTable("HitVectors", 17,
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_SizingFixedFit))
	{
		im::TableSetupColumn(LBL("Description"));
		im::TableSetupColumn(LBL("VecCnt"));
		im::TableSetupColumn(LBL("UkemiTime"));
		im::TableSetupColumn(LBL("Prio"));
		im::TableSetupColumn(LBL("PrioAni"));
		im::TableSetupColumn(LBL("KoCheck"));
		im::TableSetupColumn(LBL("VecNum"));
		im::TableSetupColumn(LBL("HitAni"));
		im::TableSetupColumn(LBL("GuardAni"));
		im::TableSetupColumn(LBL("Time"));
		im::TableSetupColumn(LBL("VecTime"));
		im::TableSetupColumn(LBL("flag"));
		im::TableSetupColumn(LBL("VecNum"));
		im::TableSetupColumn(LBL("HitAni"));
		im::TableSetupColumn(LBL("GuardAni"));
		im::TableSetupColumn(LBL("Time"));
		im::TableSetupColumn(LBL("VecTime"));
		im::TableHeadersRow();
		im::EndTable();
	}
}

#endif /* FRAME_DISP_COMMON_H_GUARD */

