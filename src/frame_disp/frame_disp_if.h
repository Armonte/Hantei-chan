#ifndef FRAME_DISP_IF_H_GUARD
#define FRAME_DISP_IF_H_GUARD

#include "frame_disp_common.h"
#include "bof_extensions.h"
#include "bof_post_port.h"
#include "../cg.h"
#include <vector>
#include "../i18n.h"
#include "game_label_ui.h"
#include "../ui/ui_layout2.h"

// ============================================================================
// Condition (IF) Display - ORGANIZED BY CATEGORY
// ============================================================================
// Displays and edits Frame_IF data (condition system for branching logic)
//
// Frame_IF controls all conditional branching in patterns with 152 types
// organized into 7 logical categories:
//
// 📥 INPUT CHECKS (Types 1, 6, 7, 11, 31, 35)
//    - Directional input, lever/trigger checks, command inputs
//
// 📍 PHYSICS/POSITION (Types 4, 12, 13, 26, 29, 70)
//    - Vector checks, distance, screen position, borders
//
// ⚔️  COMBAT CHECKS (Types 3, 17, 27, 38, 51, 52, 54)
//    - Hit checks, hit count, getting hurt, shield, throw
//
// 📦 COLLISION CHECKS (Types 14, 15, 19, 20)
//    - Box collisions, captures, reflections
//
// 🎭 STATE CHECKS (Types 5, 18, 21, 28, 30, 32, 36, 37, 41)
//    - KO, character checks, facing direction, meter mode
//
// 🔄 CONTROL FLOW (Types 8, 9, 10, 40)
//    - Random, loops, timers
//
// 🔧 MISC/SYSTEM (Types 2, 16, 22-25, 33, 34, 39, 42, 53, 55, 60+)
//    - Effect despawn, scrolling, BG checks, variables, sound, homing
//
// The switch statement below is organized in these categories for clarity.
// Each category is clearly marked with comments for easy navigation.
//
// Parameter meanings: docs/tag_research/MBAA_NAME_AUDIT.md section 3 (IDA-verified
// MBAA Cond_Dispatch 0x4693E0). Docs number params from 1 (p1 = p[0]).
// Every IF "jump" is Character_JumpToFrame: a FRAME of the current pattern.
// Only some types queue a PATTERN instead (IF 1 below 10000; IF 3/14/25 at
// 10000+; IF 7, 8, 12, 13, 27, 37). The helpers below label each case.
// Labels updated from gonp's HA6 doc, 2026-11 (MBAACC only; UNI2/MBTL use
// game_label_ui.h). Where it disagrees with the Cond_Dispatch reading above,
// the tooltip keeps both.
// ============================================================================


template<typename GroupClipboardType = std::vector<Frame_IF>>
inline void IfDisplay(std::vector<Frame_IF> *ifList_, Frame_IF *singleClipboard = nullptr, FrameData *frameData = nullptr, int patternIndex = -1, std::function<void()> onModified = nullptr, GroupClipboardType *groupClipboard = nullptr)
{
	// Helper lambda to mark both frameData and character as modified
	auto markModified = [&]() {
		if (frameData && patternIndex >= 0) {
			frameData->mark_modified(patternIndex);
		}
		if (onModified) {
			onModified();
		}
	};

	std::vector<Frame_IF> & ifList = *ifList_;
	int noteFrame = -1;
	if (frameData && patternIndex >= 0) {
		auto* seq = frameData->get_sequence(patternIndex);
		if (seq) for (int f = 0; f < (int)seq->frames.size(); ++f)
			if (&seq->frames[f].IF == ifList_) { noteFrame = f; break; }
	}
	const float width = ui::Px(75.f);   // follows the font size (ui_style.h); bof:: helpers and manual combos

	// Label-first form (ui_style.h LabelForm). The rows of one condition share a label column; a form is opened lazily by
	// the first row and closed (FormBreak) before anything that is not a "label | field" row (bit fields, notes, bof::).
	bool formOpen = false;
	int formSeq = 0;
	float lw = 0.f;
	auto FormBreak = [&]() {
		if(formOpen) { ui::EndLabelForm(); formOpen = false; }
	};
	auto FormOpen = [&]() {
		if(!formOpen) {
			char id[32];
			snprintf(id, sizeof(id), "##if_form%d", formSeq++);
			formOpen = ui::BeginLabelForm(id, lw);
		}
		return formOpen;
	};
	// Width of a trailing "(?)" marker after a field.
	const auto markW = [&]() { return ui::LabelTextW("(?)") + im::GetStyle().ItemSpacing.x; };
	// Starts a "label | field" row and returns the field's hidden id. `trailW` keeps that much of the value column for items
	// that follow the field on its line; narrow = a number field (FieldW) followed by an annotation of any length.
	auto Row = [&](const char* label, float trailW = 0.f, bool narrow = false) -> const char* {
		if(!FormOpen()) return LBL(label);
		const char* id = ui::FormRow(LBL(label));
		const float avail = im::GetContentRegionAvail().x;
		if(narrow) im::SetNextItemWidth(std::min(avail - trailW, ui::FieldW()));
		else if(trailW > 0.f) im::SetNextItemWidth(std::max(ui::FieldW() * 0.6f, avail - trailW));
		return id;
	};
	// ShowComboWithManual with the label in the label column (its LBL() leaves a "##" id as it is).
	auto ComboManual = [&](const char* label, int* value, const char* const* items, int count, float trailW = 0.f) {
		const char* id = Row(label);
		const float w = std::max(ui::FieldW(), im::GetContentRegionAvail().x - trailW);
		return ShowComboWithManual(id, value, items, count, w, width);
	};

	auto ShowTooltipMarker = [&](const char* tooltip) {
		if(tooltip) {
			im::SameLine(); im::TextDisabled("(?)");
			if(im::IsItemHovered()) Tooltip(tooltip);
		}
	};

	// Frame in the current pattern (Character_JumpToFrame). No pattern semantics.
	auto ShowFrameField = [&](const char* label, int* value, const char* tooltip = nullptr) {
		if(im::InputInt(Row(label, markW()), value, 0, 0)) markModified();
		ShowTooltipMarker(tooltip ? tooltip : "Frame in the current pattern");
	};

	// Pattern number (queued pattern), shown with its name. The (?) comes before the name so a long name cannot push it out.
	auto ShowPatternField = [&](const char* label, int* value, const char* tooltip = nullptr) {
		if(im::InputInt(Row(label, im::GetFrameHeight() + markW(), true), value, 0, 0)) markModified();
		if(PatternPickerButton(label, value, frameData)) markModified();
		ShowTooltipMarker(tooltip);
		if(frameData && *value >= 0 && *value < frameData->get_sequence_count()) {
			im::SameLine(); im::TextDisabled("[%s]", frameData->GetDecoratedName(*value).c_str());
		}
	};

	// IF 3/14/25 style: < 10000 = jump to frame, >= 10000 = queue pattern (value - 10000).
	auto ShowJumpField = [&](const char* label, int* value, const char* tooltip = nullptr) {
		if(im::InputInt(Row(label, markW(), true), value, 0, 0)) markModified();
		ShowTooltipMarker(tooltip ? tooltip : "Frame in the current pattern.\n10000+N queues pattern N instead");
		if(frameData && *value >= 10000) {
			int patternNum = *value - 10000;
			if(patternNum >= 0 && patternNum < frameData->get_sequence_count()) {
				im::SameLine(); im::TextDisabled(TXT("[queue %s]"), frameData->GetDecoratedName(patternNum).c_str());
			}
		}
	};

	// Command ID field (IF 11/31/35): the command's input and comment from the loaded _c.txt, a picker listing the
	// commands with their patterns, and (IF 11/35) a button that follows to the pattern the command queues (#143).
	// `follow`: 0 input check only (IF 31), 1 queues the command's pattern, 2 IF 11 whose frame field overrides it.
	const bool useCommands = frameData && !frameData->m_commands.empty() && cmdrefs::GameUsesCommandFile(frameData->game());
	auto ShowCommandField = [&](const char* label, int* value, const char* tooltip = nullptr, int follow = 0) {
		const float buttons = useCommands ? im::GetFrameHeight() * (follow ? 2.f : 1.f) + 4.f : 0.f;
		if(im::InputInt(Row(label, buttons + (tooltip ? markW() : 0.f), true), value, 0, 0)) markModified();
		if(!useCommands) { ShowTooltipMarker(tooltip); return; }
		if(CommandPickerButton(label, value, frameData)) markModified();
		const Command* cmd = cmdrefs::FindCommand(frameData->m_commands, *value);
		if(follow) {
			const int target = cmd ? cmd->pattern : -1;
			const bool valid = target >= 0 && target < frameData->get_sequence_count() && CurrentPatternNavigateHook().go;
			im::PushID(label);
			im::SameLine(0, 2.f);
			im::BeginDisabled(!valid);
			if(im::ArrowButton("##follow", ImGuiDir_Right) && valid) CurrentPatternNavigateHook().go(target);
			im::EndDisabled();
			if(im::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
				if(valid) {
					std::string tip = std::string(TXT("Go to the command's pattern: ")) + frameData->GetDecoratedName(target);
					if(follow == 2) tip += std::string("\n") + TXT("Not queued: \"Frame to transition to\" is set, so a match jumps to that frame of this pattern instead");
					Tooltip(tip.c_str());
				} else {
					Tooltip(TXT("No pattern: the command ID is not in the loaded command file"));
				}
			}
			im::PopID();
		}
		ShowTooltipMarker(tooltip);
		if(cmd) {
			im::SameLine();
			if(!cmd->comment.empty())
				im::TextDisabled("[%s - %s] -> %d", cmd->input.c_str(), cmd->comment.c_str(), cmd->pattern);
			else
				im::TextDisabled("[%s] -> %d", cmd->input.c_str(), cmd->pattern);
		} else if(*value != 0) {
			im::SameLine(); im::TextDisabled("%s", TXT("[not in command file]"));
		}
	};

	// Condition type names, character lists, and other labels are now in framedata_labels.h

	int deleteI = -1;
	static int dragSourceIndex = -1;
	static bool reorderedThisFrame = false;
	reorderedThisFrame = false; // Reset at start of frame
	static std::vector<int> manualEditMode; // Track manual edit mode per condition (int instead of bool for ImGui)
	if(manualEditMode.size() != ifList.size()) {
		manualEditMode.resize(ifList.size(), 0);
	}
	
	// Track collapsed state per item
	static std::vector<bool> collapsedStates;
	if(collapsedStates.size() != ifList.size()) {
		collapsedStates.resize(ifList.size(), false);
	}

	for( int i = 0; i < ifList.size(); i++)
	{
		im::PushID(i);
		
		// Build header label with condition type
		int typeIndex = ifList[i].type;
		if(typeIndex < 0) typeIndex = 0;
		char headerLabel[256];
		const auto& condLabels = ConditionTypeLabels();
		// UNI2/UNIB/UNIST/MBTL: that game's table (game_labels.h), never MBAACC's.
		const Ha6Game labelGame = frameData ? frameData->game() : Ha6Game::MBAACC;
		const bool ownLabels = GameHasOwnLabels(labelGame);
		if(ownLabels) {
			snprintf(headerLabel, sizeof(headerLabel), TXT("Condition %d: %s"), i, GameLabelUiTitle(labelGame, GameLabelKind::IF, ifList[i].type).c_str());
		} else if(typeIndex < (int)condLabels.size()) {
			snprintf(headerLabel, sizeof(headerLabel), TXT("Condition %d: %s"), i, TXT(condLabels[typeIndex]));
		} else {
			snprintf(headerLabel, sizeof(headerLabel), TXT("Condition %d: Type %d"), i, ifList[i].type);
		}
		
		// Track start position of item
		ImVec2 itemStartPos = im::GetCursorScreenPos();
		
		// Drag handle button - use ASCII characters for compatibility
		if(im::Button("=", ImVec2(im::GetFrameHeight(), im::GetFrameHeight()))) {
			// Button click does nothing, just for visual
		}
		if(im::BeginDragDropSource(ImGuiDragDropFlags_None)) {
			im::SetDragDropPayload("CONDITION_ITEM", &i, sizeof(int));
			im::Text(TXT("Moving condition %d"), i);
			im::EndDragDropSource();
			dragSourceIndex = i;
		}
		im::SameLine();
		
		// Collapsible header - use stored collapsed state
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_None;
		if(!collapsedStates[i]) {
			flags |= ImGuiTreeNodeFlags_DefaultOpen;
		}
		if (gSettings.compactUi) im::PushStyleColor(ImGuiCol_Text, ui::ConditionsColor);
		bool isOpen = im::CollapsingHeader(headerLabel, flags);
		if (gSettings.compactUi) im::PopStyleColor();
		collapsedStates[i] = !isOpen; // Update stored state
		if(CurrentRecordNoteHook().draw) CurrentRecordNoteHook().draw(false, i, ifList[i].type);
		
		if(isOpen) {
			im::Indent();
			
			// One label column for this condition: the common labels, capped at 42% of the pane (longer ones wrap, full text
			// in a tooltip), so Japanese at 1280 does not push the fields out of the pane.
			lw = ui::LabelColW({LBL("Type"), LBL("Frame to jump to"), LBL("Pattern to queue"), LBL("Jump to"),
				LBL("Projectile var decrease"), LBL("Hitstop on collision"), LBL("Opponent state"), LBL("Command ID")});
			if(ownLabels) lw = std::max(lw, GameConditionLabelColW(ifList[i], labelGame));   // Type and the label-table rows share it

			// Type dropdown
			if(ownLabels) {
				if(im::InputInt(Row("Type", 0.f, true), &ifList[i].type, 0, 0)) markModified();
				// the type's name after the field when it fits, else under it (1280 / Japanese clipped it at the pane edge)
				const std::string title = GameLabelUiTitle(labelGame, GameLabelKind::IF, ifList[i].type);
				im::SameLine();
				if(im::GetContentRegionAvail().x >= im::CalcTextSize(title.c_str()).x) im::TextDisabled("%s", title.c_str());
				else { im::NewLine(); im::PushTextWrapPos(0.f); im::TextDisabled("%s", title.c_str()); im::PopTextWrapPos(); }
			} else if(typeIndex >= (int)condLabels.size()) {
				// Handle special cases (50+, 100+, 150+)
				if(im::InputInt(Row("Type", 0.f, true), &ifList[i].type, 0, 0)) markModified();
			} else {
				if(i18n::Combo(Row("Type"), &typeIndex, condLabels.data(), (int)condLabels.size())) {
					ifList[i].type = typeIndex;
					markModified();
				}
			}

			// Manual / Delete on their own row under the type, in the value column.
			if(FormOpen()) ui::FormRow("");
			bool manualMode = manualEditMode[i] != 0;
			if(im::Checkbox(LBL("Manual"), &manualMode)) {
				manualEditMode[i] = manualMode ? 1 : 0;
			}
			if(im::IsItemHovered()) {
				Tooltip("Enable raw parameter editing for undocumented values");
			}

			i18n::SameLineFit(i18n::ButtonWidth(LBL("Delete")), 10.f);
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1,0,0,0.4));
			if(im::Button(LBL("Delete")))
				deleteI = i;
			ImGui::PopStyleColor();
			FormBreak();
			ui::FormSection(TXT("Parameters"));

		// Smart parameter fields based on type
		int* p = ifList[i].parameters;

		// If manual mode is enabled, show raw parameter editing
		if(manualEditMode[i]) {
			im::TextWrapped("%s", TXT("Raw parameters:"));
			if(im::InputScalarN("##params", ImGuiDataType_S32, p, 6, NULL, NULL, "%d", 0)) markModified();
			// UNI2/MBTL read 10 parameters (Han6_LoadFrameIF); MBAACC files use 9.
			const int nRaw2 = (frameData && frameData->usesUniFormat()) ? kMaxIfParams - 6 : 3;
			if(im::InputScalarN("##params2", ImGuiDataType_S32, p+6, nRaw2, NULL, NULL, "%d", 0)) markModified();
		} else if(ownLabels) {
			DrawGameConditionUI(ifList[i], labelGame, markModified, lw);
		} else {
		// Otherwise show smart UI based on type
		switch(ifList[i].type) {
			case 1: // Jump on lever input
				if(im::DragInt(Row("Direction (numpad)", markW()), &p[0])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("0=neutral, 2=down, 4=left, 6=right, 8=up, etc.\n10=both 6 and 3");

				// NOTE: IF 1 is the reverse of IF 3/14/25 (MBAA Cond1_JumpOnLeverInput 0x4694BB).
				if(im::InputInt(Row("Target", markW(), true), &p[1], 0, 0)) markModified();
				ShowTooltipMarker("< 10000: queue this pattern (priority 0)\n10000+N: jump to frame N of the current pattern");
				if(p[1] >= 10000) {
					im::SameLine(); im::TextDisabled(TXT("[frame %d]"), p[1] - 10000);
				} else if(frameData && p[1] >= 0 && p[1] < frameData->get_sequence_count()) {
					im::SameLine(); im::TextDisabled(TXT("[queue %s]"), frameData->GetDecoratedName(p[1]).c_str());
				}

				if(im::Checkbox(Row("Negate condition"), (bool*)&p[2])) markModified();
				break;

			case 2: // Effect despawn conditions
			{
				unsigned int flagIdx = -1;
				FormBreak();
				if(BitField("Despawn flags", (unsigned int*)&p[0], &flagIdx, 2)) markModified();
				switch(flagIdx) {
					case 0: Tooltip("Despawn outside camera X bounds"); break;
					case 1: Tooltip("Despawn outside camera Y bounds"); break;
				}

				if(im::Checkbox(Row("Despawn on landing"), (bool*)&p[1])) markModified();

				if(im::Checkbox(Row("Despawn on pattern transition"), (bool*)&p[2])) markModified();

				if(im::DragInt(Row("Projectile var decrease", markW()), &p[3])) markModified();
				ShowTooltipMarker("Amount to decrease the projectile variable by on despawn");
				break;
			}

			case 4: // Vector check
				ShowFrameField("Frame to jump to", &p[0]);

				if(i18n::Combo(Row("X velocity"), &p[1], "0: No check\0001: Backwards (negative)\0002: Forwards (positive)\0")) markModified();

				if(i18n::Combo(Row("Y velocity"), &p[2], "0: No check\0001: Down (positive)\0002: Up (negative)\0")) markModified();
				break;

			case 8: // Random check
				if(p[2]) ShowPatternField("Pattern to queue", &p[0], "Queues pattern p1 + random(0, p4)");
				else ShowFrameField("Frame to jump to", &p[0]);

				if(im::DragInt(Row("Chance", markW()), &p[1])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("Passes if random(512) < chance (max 512)");

				if(im::Checkbox(Row("Queue pattern instead of frame jump"), (bool*)&p[2])) markModified();

				if(p[2]) {
					if(im::DragInt(Row("Random pattern range", markW()), &p[3])) markModified();
					ShowTooltipMarker("Pattern = p1 + random(0, range)");
				}

				if(im::Checkbox(Row("Alternate RNG pool (p8)", markW()), (bool*)&p[7])) markModified();
				ShowTooltipMarker("Use the alternate RNG pool.\nEarlier label: deterministic RNG");
				break;

			case 3: // Branch on hit
				ShowJumpField("Jump to", &p[0]);

				if(ComboManual("Hit condition", &p[1], hitConditions, IM_ARRAYSIZE(hitConditions), markW())) markModified();
				ShowTooltipMarker("All hits must be used up. +100 = no OTG");

				if(i18n::Combo(Row("Opponent state"), &p[2], opponentStateList, IM_ARRAYSIZE(opponentStateList))) markModified();

				if(im::DragInt(Row("Projectile var decrease"), &p[3])) markModified();
				break;

			case 6: // Lever & Trigger check (Frame)
			case 7: // Lever & Trigger check (Pattern)
				if(im::DragInt(Row("Lever direction", markW()), &p[0])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("Numpad notation\n0=5(neutral), 5=nothing, 10=6/4, 13=1/2/3, 255=any");

				{
					unsigned int flagIdx = -1;
					FormBreak();
					if(BitField("Buttons", (unsigned int*)&p[1], &flagIdx, 8)) markModified();
					switch(flagIdx) {
						case 0: Tooltip("A button"); break;
						case 1: Tooltip("B button"); break;
						case 2: Tooltip("C button"); break;
						case 3: Tooltip("D button"); break;
					}
					im::SameLine(); im::TextDisabled("(?)");
					if(im::IsItemHovered()) Tooltip("255 = buttons don't matter");
				}

				if(ifList[i].type == 6) ShowFrameField("Frame to jump to", &p[2], "Frame in the current pattern (+ current frame if p5 != 0).\nSkips the first frame of the destination; a 1f destination is skipped\naltogether (its conditions, but NOT its effects)");
				else ShowPatternField("Pattern to queue", &p[2], "Queued at priority 500");

				{
					unsigned int flagIdx = -1;
					FormBreak();
					if(BitField("Flags", (unsigned int*)&p[3], &flagIdx, 8)) markModified();
					switch(flagIdx) {
						case 0: Tooltip("Negate the condition"); break;
						case 1: Tooltip("Can be held (usually needed for bit 0 to work as desired)"); break;
						case 2: Tooltip("Require any button (instead of all)"); break;
						case 3: Tooltip("Cannot be in hitstun or blocking"); break;
						case 4: Tooltip("Cannot be in hitstun or blocking (listed twice in gonp's doc; difference from bit 3 unknown)"); break;
						case 5: Tooltip("Only on hit"); break;
					}
				}
				break;

			case 11: // Additional command input check
			{
				ShowCommandField("Command ID", &p[0], "From _c.txt file, column 1", p[2] == 0 ? 1 : 2);

				const char* const cond11When[] = {
					"0: Always",
					"1: On hit, block, or clash",
					"2: On hit",
					"3: On block or clash",
				};
				if(ComboManual("When", &p[1], cond11When, IM_ARRAYSIZE(cond11When))) markModified();

				if(im::DragInt(Row("Frame to transition to", markW()), &p[2])) markModified();
				ShowTooltipMarker("Frame of the current pattern; overrides the command's pattern transition");

				const char* const cond11State[] = {
					"0: Always",
					"1: Grounded hit (according to When)",
					"2: Air hit (according to When)",
				};
				if(ComboManual("Opponent state", &p[3], cond11State, IM_ARRAYSIZE(cond11State))) markModified();

				if(im::DragInt(Row("Priority", markW()), &p[7])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("Parameter 8 (p[7]; MBAA Cond_TryCommandFollowup reads it for IF 11/35)\n0: priority 5000\n1-9999: priority = 5000 - value\n10000+: priority = value - 10000");
				break;
			}

			case 35: // Custom cancel command check
			{
				const char* const cancelConditions[] = {
					"0: Always",
					"1: On hit, block, or clash",
					"2: On hit",
					"3: On block or clash",
					"256: On grounded hit, block, clash, or shield",
					"257: On grounded hit, block, or clash",
					"258: On grounded hit",
					"259: On grounded block or clash",
					"512: On air hit, block, clash, or shield",
					"513: On air hit, block, or clash",
					"514: On air hit",
					"515: On air block or clash",
				};

				{
					int condIdx = p[0];
					const char* condPreview = "Custom value";
					for(int h = 0; h < IM_ARRAYSIZE(cancelConditions); h++) {
						if(atoi(cancelConditions[h]) == condIdx) {
							condPreview = cancelConditions[h];
							break;
						}
					}
					if(im::BeginCombo(Row("Condition"), condPreview)) {
						for(int h = 0; h < IM_ARRAYSIZE(cancelConditions); h++) {
							bool selected = (atoi(cancelConditions[h]) == condIdx);
							if(im::Selectable(cancelConditions[h], selected)) {
								p[0] = atoi(cancelConditions[h]);
								markModified();
							}
							if(selected)
								im::SetItemDefaultFocus();
						}
						im::EndCombo();
					}
				}

				ShowCommandField("Command ID 1", &p[1], "From _c.txt file, column 1", 1);
				ShowCommandField("Command ID 2", &p[2], nullptr, 1);
				ShowCommandField("Command ID 3", &p[3], nullptr, 1);
				ShowCommandField("Command ID 4", &p[4], nullptr, 1);

				if(im::DragInt(Row("Priority", markW()), &p[7])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("Parameter 8 (p[7]; MBAA Cond_TryCommandFollowup reads it for IF 11/35)\n0: priority 5000\n1-9999: priority = 5000 - value\n10000+: priority = value - 10000");
				break;
			}

			case 13: // Screen edge check (MBAA Cond13_ScreenEdgeCheck)
			{
				ShowPatternField("Pattern", &p[0], "Pattern to queue when at the edge (-1 = none)\n"
					"gonp's HA6 doc: frame to jump to (add 10000 for a pattern jump)");
				if(im::Checkbox(Row("Queue now (prio 1000)", markW()), (bool*)&p[1])) markModified();
				ShowTooltipMarker("Off: pattern is stored as pending (priority 255)");
				if(im::InputInt(Row("Stance filter", markW()), &p[2], 0, 0)) markModified();
				ShowTooltipMarker("255 = any stance");
				if(im::InputInt(Row("Distance from edge (px)"), &p[3], 0, 0)) markModified();
				if(im::InputInt(Row("Edge side", markW()), &p[4], 0, 0)) markModified();
				ShowTooltipMarker("0 = either, 1/2 = exclude one side (facing-relative)");
				unsigned int flagIdx = -1;
				FormBreak();
				if(BitField("Actions", (unsigned int*)&p[5], &flagIdx, 2)) markModified();
				switch(flagIdx) {
					case 0: Tooltip("Reverse X velocity"); break;
					case 1: Tooltip("Flip facing"); break;
				}
				break;
			}

			case 14: // Box collision check
			{
				ShowJumpField("Jump to", &p[0]);

				const char* const cond14Target[] = {
					"0: Enemies only",
					"1: Allies only",
					"2: Both",
				};
				if(ComboManual("Check target", &p[1], cond14Target, IM_ARRAYSIZE(cond14Target), markW())) markModified();
				im::SameLine(); im::TextDisabled("(?)");
				if(im::IsItemHovered()) Tooltip("Add +100X for 'not cornered' check");

				const char* const cond14BoxType[] = {
					"0: Hitbox (no cmd grabs, clashable)",
					"1: Collision Box",
					"2: Hurtbox",
					"3: Special Box 1",
					"4: Special Box 2",
					"5: Special Box 3",
					"6: Special Box 4",
					"7: Special Box 5",
					"8: Special Box 6",
					"9: Special Box 7",
					"10: Special Box 8",
					"11: Special Box 9",
					"12: Special Box 10",
					"13: Special Box 11",
					"14: Special Box 12",
					"15: Special Box 13",
					"16: Special Box 14",
					"17: Special Box 15",
					"18: Special Box 16",
					"1000: No hit consumption, just hitbox",
					"10000: Stand guardable, no hitgrabs",
					"20000: Crouch guardable, no hitgrabs",
					"30000: No hitgrabs",
					"40000: Stand guardable, hitgrabs only",
					"50000: Crouch guardable, hitgrabs only",
					"60000: Hitgrabs only",
					"70000: Stand guardable",
					"80000: Crouch guardable",
				};
				if(ComboManual("Box type", &p[2], cond14BoxType, IM_ARRAYSIZE(cond14BoxType))) markModified();

				if(im::DragInt(Row("Hitstop on collision"), &p[3])) markModified();

				const char* const cond14Turn[] = {
					"0: No turnaround",
					"2: Turn towards collider",
					"4: Turn away from collider",
				};
				if(ComboManual("Turn direction", &p[4], cond14Turn, IM_ARRAYSIZE(cond14Turn))) markModified();
				FormBreak();
				bof::DrawIf14Filters(p, width, markModified); // Extended profile only
				break;
			}

			case 16: // Be affected by scrolling
				if(im::Checkbox(Row("By X", markW()), (bool*)&p[0])) markModified();
				ShowTooltipMarker("Uncertain in gonp's HA6 doc (by X?)");

				if(im::Checkbox(Row("By Y", markW()), (bool*)&p[1])) markModified();
				ShowTooltipMarker("Uncertain in gonp's HA6 doc (by Y?)");
				break;

			case 17: // Branch according to number of hits
				ShowFrameField("Frame to jump to", &p[0]);

				if(im::DragInt(Row("Number of hits"), &p[1])) markModified();

				if(im::DragInt(Row("Projectile var decrease", markW()), &p[2])) markModified();
				ShowTooltipMarker("1s place: Value\n10s place: Variable ID");
				break;

			case 24: // Projectile flag/variable check
				ShowFrameField("Frame to jump to", &p[0]);

				if(im::DragInt(Row("Variable ID and Value", markW()), &p[1])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("1s place: Value\n10s place: Variable ID");
				break;

			case 21: // Enemy character check (off in TAG/TEAM modes)
				ShowFrameField("Frame to jump to", &p[0], "Frame in the current pattern.\nDisabled in TAG/TEAM modes");

				if(ComboManual("Character", &p[1], characterList, IM_ARRAYSIZE(characterList), markW())) markModified();
				im::SameLine(); im::TextDisabled("(?)");
				if(im::IsItemHovered()) Tooltip("Add 50 for boss version");
				break;

			case 25: // Variable comparison
				ShowJumpField("Jump to", &p[0]);

				if(im::DragInt(Row("Variable ID"), &p[1])) markModified();

				if(im::DragInt(Row("Compare value"), &p[2])) markModified();

				if(i18n::Combo(Row("Comparison"), &p[3], comparisonTypes, IM_ARRAYSIZE(comparisonTypes))) markModified();
				break;

			case 26: // Check lever and change vector
				if(im::DragInt(Row("Direction", markW()), &p[0])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("0-9: Numpad direction\n10: Only 6/4 (x only)\n11: 4,6,7,8,9 (x+y)");

				if(im::DragInt(Row("X Speed per frame"), &p[1])) markModified();

				if(im::DragInt(Row("Y Speed per frame"), &p[2])) markModified();

				if(im::DragInt(Row("Max speed"), &p[3])) markModified();
				break;

			case 27: // Branch when owner thrown/hurt/blocking
			{
				if(p[1] == 0) ShowPatternField("Pattern to queue", &p[0], "Queued at priority 300");
				else ShowFrameField("Frame to jump to", &p[0]);

				int jumpKind = p[1] != 0;
				if(i18n::Combo(Row("Jump type"), &jumpKind, "Queue pattern\0Jump to frame\0")) { p[1] = jumpKind; markModified(); }

				unsigned int flagIdx = -1;
				FormBreak();
				if(BitField("Trigger flags", (unsigned int*)&p[2], &flagIdx, 3)) markModified();
				switch(flagIdx) {
					case 0: Tooltip("When the owner is thrown"); break;
					case 1: Tooltip("When the owner is in hitstun (not blocking)"); break;
					case 2: Tooltip("When the owner is blocking"); break;
				}
				break;
			}

			case 31: // Change variable on command input
				ShowCommandField("Move ID", &p[0], "Command ID from _c.txt");

				if(im::DragInt(Row("Variable ID"), &p[1])) markModified();

				if(im::InputInt(Row("Value"), &p[2], 0, 0)) markModified();
				break;

			case 30: // Facing direction check
				if(im::DragInt(Row("Frame to jump to"), &p[0])) markModified();

				if(i18n::Combo(Row("Check facing"), &p[1], "Right\0Left\0")) markModified();
				break;

			case 33: // Sound effect state check (medium confidence)
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Sound ID (?)", markW()), &p[1], 0, 0)) markModified();
				ShowTooltipMarker("255 = any character-slot sound (?)");
				if(im::InputInt(Row("Mode (?)"), &p[2], 0, 0)) markModified();
				break;

			case 34: // Homing
			{
				// gonp's HA6 doc, 2026-11 (see Hime 75+76, 210+208, 211+209 and C.Mech 176+235).
				const char* const homingTypes[] = {
					"0: Accelerated tracking of enemy",
					"1: Tracking of enemy",
					"2: Tracking of owner",
				};
				if(ComboManual("Tracking type", &p[8], homingTypes, IM_ARRAYSIZE(homingTypes))) markModified();
				if(p[8] == 0) {
					if(im::InputInt(Row("Acceleration"), &p[1], 0, 0)) markModified();
				} else if(p[8] == 1 || p[8] == 2) {
					if(im::InputInt(Row("X offset"), &p[0], 0, 0)) markModified();
					if(im::InputInt(Row("Y offset"), &p[1], 0, 0)) markModified();
					if(im::InputInt(Row("Unknown (p3)", markW()), &p[2], 0, 0)) markModified();
					ShowTooltipMarker("Does something if not 0");
					if(im::InputInt(Row("Velocity divisor", markW()), &p[3], 0, 0)) markModified();
					ShowTooltipMarker("0 doesn't track, but the turn flag still works");
					unsigned int flagIdx = -1;
					FormBreak();
					if(BitField("Homing flags", (unsigned int*)&p[4], &flagIdx, 1)) markModified();
					if(flagIdx == 0) Tooltip("Turn to face the target during travel");
				}
				FormBreak();
				i18n::TextDisabledWrapped("%s", TXT("See Hime/CMech patterns"));
				break;
			}

			case 37: // MBAA: queue pattern unconditionally (was "jump by selected colour" in MBAC/hantei4)
				ShowPatternField("Pattern to queue", &p[0], "Queued at priority 300");
				FormBreak();
				i18n::TextDisabledWrapped("%s", TXT("MBAA queues this pattern with no condition;"));
				i18n::TextDisabledWrapped("%s", TXT("the MBAC colour check no longer exists."));
				break;

			case 38: // Change variable on hit
			{
				if(im::DragInt(Row("Value"), &p[0])) markModified();

				const char* const cond38When[] = {
					"0: On hit",
					"1: On hit/block",
					"2: On hit/clash",
					"3: On hit/block/clash",
					"5: On block",
					"6: On clash",
					"7: On block/clash",
				};
				if(ComboManual("When", &p[1], cond38When, IM_ARRAYSIZE(cond38When), markW())) markModified();
				ShowTooltipMarker("+100 = no OTG");

				if(i18n::Combo(Row("Opponent state"), &p[2], opponentStateList, IM_ARRAYSIZE(opponentStateList))) markModified();

				if(im::DragInt(Row("Extra variable ID"), &p[3])) markModified();

				const char* const cond38Op[] = {
					"0: Set",
					"1: Add",
					"10: Set owner var",
					"11: Add owner var",
				};
				if(ComboManual("Operation", &p[4], cond38Op, IM_ARRAYSIZE(cond38Op))) markModified();
				break;
			}

			case 40: // Jump after N frames
				if(im::DragInt(Row("Frame to jump to"), &p[0])) markModified();

				if(im::DragInt(Row("Number of frames"), &p[1])) markModified();
				break;

			case 51: // Check Shield Conditions
				if(im::DragInt(Row("Frame on D release"), &p[0])) markModified();

				if(im::DragInt(Row("Frame on shield success"), &p[1])) markModified();

				if(im::DragInt(Row("Pattern on EX shield"), &p[2])) markModified();
				break;

			case 52: // Throw check
				if(im::DragInt(Row("Frame on throw success"), &p[0])) markModified();

				if(im::Checkbox(Row("Air throw"), (bool*)&p[1])) markModified();

				if(im::DragInt(Row("Frame if combo air throw"), &p[2])) markModified();

				if(i18n::Combo(Row("Bounces"), &p[7], "0: Reset bounces\0001: Don't reset bounces\000")) markModified();
				break;

			case 54: // Jump when owner thrown or hit
				ShowFrameField("Frame to jump to", &p[0], "Jumps when the owner is thrown (not in hitstop) or in hitstun.\ngonp's HA6 doc: jump on hit or block");
				break;

			case 70: // Jump on reaching screen border
				if(im::DragInt(Row("Frame at top", markW()), &p[0])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("-1 for no jump");

				if(im::DragInt(Row("Frame at bottom", markW()), &p[1])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("-1 for no jump");

				if(im::DragInt(Row("Frame at left", markW()), &p[2])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("-1 for no jump");

				if(im::DragInt(Row("Frame at right", markW()), &p[3])) markModified(); im::SameLine();
				im::TextDisabled("(?)"); if(im::IsItemHovered()) Tooltip("-1 for no jump");
				break;

			case 5: // Jump if KO flag set
				ShowFrameField("Frame to jump to", &p[0], "Jumps when this actor's KO flag is set");
				break;

			case 9: // Loop counter settings
				if(im::InputInt(Row("Loop counter value", markW()), &p[0], 0, 0)) markModified();
				ShowTooltipMarker("Sets the loop counter (actor +0x21); IF 10 tests it");
				break;

			case 10: // Loop counter check
				ShowFrameField("Frame to jump to", &p[0], "Jumps when the loop counter (set by IF 9) is 0");
				break;

			case 12: // Opponent distance check
			{
				if(p[2] & 2) ShowPatternField("Pattern to queue", &p[0], "Queued at priority 1000 (flag bit 1 set)");
				else ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Distance (px)", markW()), &p[1], 0, 0)) markModified();
				ShowTooltipMarker("Jumps if less than this (X distance from the opponent by default)");
				unsigned int flagIdx = -1;
				FormBreak();
				if(BitField("Flags", (unsigned int*)&p[2], &flagIdx, 4)) markModified();
				switch(flagIdx) {
					case 0: Tooltip("Fail if the opponent is cornered"); break;
					case 1: Tooltip("Queue pattern p1 (prio 1000) instead of a frame jump"); break;
					case 2: Tooltip("Check distance to the floor"); break;
					case 3: Tooltip("Needs Character_IsStateValid"); break;
				}
				if(im::InputInt(Row("Directional input", markW()), &p[3], 0, 0)) markModified();
				ShowTooltipMarker("0-9: jumps if the directional input matches (numpad)\n10: 4/6\n11: 4/6/7/8/9\n12: 7/8/9\n13: 1/2/3");
				if(im::InputInt(Row("Opponent X offset", markW()), &p[4], 0, 0)) markModified();
				ShowTooltipMarker("Opponent X offset to check the distance from");
				break;
			}

			case 15: // Box collision check (Capture)
			{
				ShowFrameField("Frame to jump to", &p[0], "Grabs the box target, then jumps to this frame.\ngonp's HA6 doc: add 10000 for a pattern jump?");
				const char* const cond15Target[] = {
					"0: Enemies only",
					"1: Allies only",
					"2: Both",
				};
				if(ComboManual("Check target", &p[1], cond15Target, IM_ARRAYSIZE(cond15Target), markW())) markModified();
				ShowTooltipMarker("Add +100X for 'not cornered' check");
				if(im::InputInt(Row("Own box", markW()), &p[2], 0, 0)) markModified();
				ShowTooltipMarker("Same box numbering as IF 14 (value % 1000)");
				if(im::InputInt(Row("Hitstop on contact"), &p[3], 0, 0)) markModified();
				const char* const cond15Turn[] = {
					"0: No turnaround",
					"2: Turn towards collider",
					"4: Turn away from collider",
				};
				if(ComboManual("Turn direction", &p[4], cond15Turn, IM_ARRAYSIZE(cond15Turn))) markModified();
				break;
			}

			case 18: // Check owner pattern
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Owner pattern", im::GetFrameHeight() + markW(), true), &p[1], 0, 0)) markModified();
				{
					static const PatternPickerExtra standing[] = {{256, "Owner is standing (runtime flag)"}};
					if(PatternPickerButton("Owner pattern", &p[1], frameData, standing, 1)) markModified();
					ShowTooltipMarker("Objects only: jumps when the parent/owner is in this pattern.\n256 = owner is standing (runtime flag)");
					if(p[1] == 256) { im::SameLine(); im::TextDisabled(TXT("[standing]")); }
					else if(frameData && p[1] >= 0 && p[1] < frameData->get_sequence_count()) {
						im::SameLine(); im::TextDisabled("[%s]", frameData->GetDecoratedName(p[1]).c_str());
					}
				}
				break;

			case 19: // Projectile box contact (reflection)
				{
					int selfMode = p[7] != 0;
					if(i18n::Combo(Row("Mode (p8)"), &selfMode, "0: Reflect projectile in reflection box (box 6)\0001: Reflect self on clash (switch team)\000")) { p[7] = selfMode; markModified(); }
				}
				if(p[7]) {
					ShowFrameField("Frame to jump to", &p[0], "Self switches to the attacker's team and jumps here");
					if(im::Checkbox(Row("Projectile var decrease on hit"), (bool*)&p[2])) markModified();
					if(im::DragInt(Row("Projectile var decrease", markW()), &p[3])) markModified();
					ShowTooltipMarker("1s place: Value\n10s place: Variable ID");
				} else {
					if(im::InputInt(Row("X speed (/256)", markW()), &p[0], 0, 0)) markModified();
					ShowTooltipMarker("Reflected target (and its children): team swapped,\nX velocity * -value/256 (0 = plain reverse; 256 = 1.0x)");
				}
				break;

			case 20: // Box collision check 2
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Box type 1", markW()), &p[1], 0, 0)) markModified();
				ShowTooltipMarker("Earlier label (Cond_Dispatch reading): search kind (?)");
				if(im::InputInt(Row("Box type 2", markW()), &p[2], 0, 0)) markModified();
				ShowTooltipMarker("Earlier label: box");
				if(im::InputInt(Row("On-screen test / hitstop (?)", markW()), &p[3], 0, 0)) markModified();
				ShowTooltipMarker("1 = target must be 8-312 px on screen");
				break;

			case 22: // BG number check
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Stage ID"), &p[1], 0, 0)) markModified();
				break;

			case 23: // BG type check
				FormBreak();
				im::TextWrapped("%s", TXT("Removed in MBAA - this condition does nothing"));
				break;

			case 28: // Jump if round-end phase started
				ShowFrameField("Frame to jump to", &p[0], "Jumps once the round-end phase has started\n(g_RoundEndState != 0; EF6 No 253 advances it).\nThis is not the actor's own KO state.\ngonp's HA6 doc: jump if knocked out");
				break;

			case 29: // Check X pos on screen
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Screen X"), &p[1], 0, 0)) markModified();
				{
					const char* const cond29Cmp[] = {"0: Less than", "1: Greater than"};
					if(ComboManual("Comparison", &p[2], cond29Cmp, IM_ARRAYSIZE(cond29Cmp), markW())) markModified();
				}
				ShowTooltipMarker("Jumps and clamps the position when past Screen X");
				break;

			case 32: // Jump if CPU side of CPU battle
				FormBreak();
				im::TextWrapped("%s", TXT("Arcade mode feature (used in Hime's intro)"));
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("CPU side param 1 (?)"), &p[1], 0, 0)) markModified();
				if(im::InputInt(Row("CPU side param 2 (?)"), &p[2], 0, 0)) markModified();
				break;

			case 36: // Circuit (meter) mode check
			{
				ShowFrameField("Frame to jump to", &p[0]);

				const char* const meterModes[] = {
					"0: Normal",
					"1: HEAT",
					"2: MAX",
					"3: BLOOD HEAT",
					"4: (Unused)",
					"5: Unlimited (training only)",
				};
				if(ComboManual("Meter mode", &p[1], meterModes, IM_ARRAYSIZE(meterModes))) markModified();

				if(i18n::Combo(Row("Comparison"), &p[2], "0: Equals\0001: Not equals\0")) markModified();
				break;
			}

			case 39: // Partner pattern check
				ShowFrameField("Frame to jump to", &p[0]);
				if(im::InputInt(Row("Partner pattern", markW()), &p[1], 0, 0)) markModified();
				ShowTooltipMarker("Jumps when the team's non-point member is in this pattern\n(pattern number in the PARTNER's data, e.g. Hisui/Kohaku 246).\nDisabled in TAG/TEAM modes");
				break;

			case 41: // Jump if not team point
				ShowFrameField("Frame to jump to", &p[0], "Jumps when this character has a partner and is not the point");
				break;

			case 42: // Jump if NOT at match point
				ShowFrameField("Frame to jump to", &p[0], "Jumps when this side is NOT at match point\n(Team_IsAtMatchPoint == 0)");
				break;

			case 53: // Destroy if owner left shield
				FormBreak();
				im::TextWrapped("%s", TXT("Destroys this object when the owner's frame has no IF 51"));
				i18n::TextDisabledWrapped("%s", TXT("(shield condition) and the owner is no longer shielding. No parameters."));
				break;

			case 55: // 1P/2P side branch
				ShowFrameField("Frame if even slot (1P side)", &p[0]);
				ShowFrameField("Frame if odd slot (2P side)", &p[1]);
				break;

			case 60: // Meter charge hold loop
				ShowFrameField("Frame on release", &p[0], "First run starts meter charge. Holds while the charge buttons are held,\nthe character is in circuit state 0 and not hit; otherwise jumps here");
				break;

			case 50: // Attack box touches teammate box 10
				ShowFrameField("Frame to jump to", &p[0], "Jumps when own attack boxes touch a TEAMMATE's box 10\n(hurtbox index 9). Not an opponent check (medium confidence).\ngonp's HA6 doc: effect reflection box (unused?)");
				break;

			case 100: // Partner box contact (tag touch)
				ShowFrameField("Frame to jump to", &p[0], "Point (tagFlag 0): own box #10 touches the partner ->\nBOTH characters jump to this frame and the tag request advances.\nNon-point (tagFlag != 0): copies the partner's hitstop instead.\n(MBAC used box 6; MBAA uses box #10)");
				FormBreak();
				i18n::TextDisabledWrapped("%s", TXT("Used by Hisui/Kohaku pattern 53 (touch), frame 4, p1 = 5"));
				break;

			case 150: // KO revive check
				ShowFrameField("Frame to jump to", &p[0], "Jumps when KO'd and revives used < CharaSystemData DestroyNum");
				break;

			case 151: // KO revive
				FormBreak();
				im::TextWrapped("%s", TXT("Revive: revives++, health = red health = max, KO state cleared"));
				i18n::TextDisabledWrapped("%s", TXT("No parameters"));
				break;

			case 158: case 159:
				FormBreak();
				if (bof::DrawPostCondition(ifList[i].type, p, width, frameData, markModified)) break;
				[[fallthrough]];
			case 154: case 155: case 156: case 157: // BOF only (Extended profile)
				FormBreak();
				if(bof::DrawCondition(ifList[i].type, p, width, frameData, markModified)) break;
				[[fallthrough]];
			default:
				// Generic parameter display for unknown/unimplemented types
				FormBreak();
				im::TextWrapped("%s", TXT("Parameters:"));
				if(im::InputScalarN("##params", ImGuiDataType_S32, p, 6, NULL, NULL, "%d", 0)) {
		markModified();
	}
				if(im::InputScalarN("##params2", ImGuiDataType_S32, p+6, 3, NULL, NULL, "%d", 0)) {
		markModified();
	}
				break;
		}
		} // End of manual mode else block
			FormBreak();

			// Copy button for all condition types
			if(singleClipboard && im::Button(LBL("Copy"))) {
				*singleClipboard = ifList[i];
			}
			
			im::Unindent();
		}
		
		// Track end position and create drop target covering entire item
		ImVec2 itemEndPos = im::GetCursorScreenPos();
		float itemHeight = itemEndPos.y - itemStartPos.y;
		if(itemHeight < 20.0f) itemHeight = 20.0f; // Minimum height
		
		// Create invisible button covering entire item area
		im::SetCursorScreenPos(itemStartPos);
		im::InvisibleButton("##item_dropzone", ImVec2(-1, itemHeight));
		
		// Make the entire item area a drop target with top/bottom split
		if(im::BeginDragDropTarget()) {
			ImVec2 mousePos = im::GetMousePos();
			float midPoint = itemStartPos.y + itemHeight * 0.5f;
			bool isTopHalf = mousePos.y < midPoint;
			
			// Visual feedback: highlight the half we're hovering over
			ImU32 highlightColor = im::GetColorU32(ImGuiCol_DragDropTarget);
			ImVec2 windowPos = im::GetWindowPos();
			ImVec2 windowSize = im::GetWindowSize();
			float drawMidPoint = itemStartPos.y + itemHeight * 0.5f;
			float itemWidth = windowSize.x - (itemStartPos.x - windowPos.x);
			
			if(isTopHalf) {
				// Highlight top half
				im::GetWindowDrawList()->AddRectFilled(
					ImVec2(itemStartPos.x, itemStartPos.y),
					ImVec2(itemStartPos.x + itemWidth, drawMidPoint),
					(highlightColor & 0x00FFFFFF) | 0x20000000); // Semi-transparent
				im::GetWindowDrawList()->AddLine(
					ImVec2(itemStartPos.x, drawMidPoint),
					ImVec2(itemStartPos.x + itemWidth, drawMidPoint),
					highlightColor, 3.0f);
			} else {
				// Highlight bottom half
				im::GetWindowDrawList()->AddRectFilled(
					ImVec2(itemStartPos.x, drawMidPoint),
					ImVec2(itemStartPos.x + itemWidth, itemEndPos.y),
					(highlightColor & 0x00FFFFFF) | 0x20000000); // Semi-transparent
				im::GetWindowDrawList()->AddLine(
					ImVec2(itemStartPos.x, drawMidPoint),
					ImVec2(itemStartPos.x + itemWidth, drawMidPoint),
					highlightColor, 3.0f);
			}
			
			if(const ImGuiPayload* payload = im::AcceptDragDropPayload("CONDITION_ITEM")) {
				if(!reorderedThisFrame) {
					int sourceIdx = *(const int*)payload->Data;
					if(sourceIdx != i && sourceIdx >= 0 && sourceIdx < ifList.size()) {
						// Determine desired final position in the ORIGINAL array
						int desiredPos;
						if(isTopHalf) {
							// Insert above this item
							desiredPos = i;
						} else {
							// Insert below this item
							desiredPos = i + 1;
						}
						
						// Reorder: move source to target position
						Frame_IF temp = ifList[sourceIdx];
						int tempManual = manualEditMode[sourceIdx];
						bool tempCollapsed = collapsedStates[sourceIdx];
						
						// Remove from source
						ifList.erase(ifList.begin() + sourceIdx);
						manualEditMode.erase(manualEditMode.begin() + sourceIdx);
						collapsedStates.erase(collapsedStates.begin() + sourceIdx);
						
						// Calculate insert position in the NEW array (after removal)
						int insertPos = desiredPos;
						if(sourceIdx < desiredPos) {
							// Source was removed before the desired position, so adjust
							insertPos = desiredPos - 1;
						}
						
						// Clamp insert position
						if(insertPos < 0) insertPos = 0;
						if(insertPos > ifList.size()) insertPos = ifList.size();
						
						// Insert at target position
						if (noteFrame >= 0) frameData->notes.move(patternIndex, noteFrame, false, sourceIdx, insertPos, (int)ifList.size() + 1);
						ifList.insert(ifList.begin() + insertPos, temp);
						manualEditMode.insert(manualEditMode.begin() + insertPos, tempManual);
						collapsedStates.insert(collapsedStates.begin() + insertPos, tempCollapsed);
						markModified();
						reorderedThisFrame = true;
					}
				}
			}
			im::EndDragDropTarget();
		}
		
		// Restore cursor position
		im::SetCursorScreenPos(itemEndPos);

		im::PopID();
	}


	if(deleteI >= 0) {
		if (noteFrame >= 0) frameData->notes.erase(patternIndex, noteFrame, false, deleteI, (int)ifList.size());
		ifList.erase(ifList.begin() + deleteI);
		manualEditMode.erase(manualEditMode.begin() + deleteI);
		collapsedStates.erase(collapsedStates.begin() + deleteI);
		markModified();
	}

	// Add / Copy all / Paste all / Add copy: equal-width cells that wrap into even rows (ui_layout2.h ButtonGrid).
	ui::ButtonGrid grid = groupClipboard
		? ui::ButtonGrid({LBL("Add"), LBL("Copy all"), LBL("Paste all"), LBL("Add copy")})
		: ui::ButtonGrid({LBL("Add")});
	if(grid.Button(LBL("Add"))) {
		ifList.push_back({});
		manualEditMode.push_back(0);
		collapsedStates.push_back(false); // New items start expanded
		markModified();
	}

	if(groupClipboard) {
		if(grid.Button(LBL("Copy all"))) {
			CopyVectorContents<Frame_IF>(*groupClipboard, ifList);
		}
		if(grid.Button(LBL("Paste all"))) {
			if (noteFrame >= 0) frameData->notes.remap(patternIndex, noteFrame, false, std::vector<int>(ifList.size(), -1));
			CopyVectorContents<Frame_IF>(ifList, *groupClipboard);
			markModified();
		}
		if(grid.Button(LBL("Add copy"))) {
			if(singleClipboard) {
				ifList.push_back(*singleClipboard);
				manualEditMode.push_back(0);
				markModified();
			}
		}
	}
}

// Forward declaration for smart effect UI
static inline void DrawSmartEffectUI(Frame_EF& effect, FrameData* frameData, int patternIndex, std::function<void()> markModified);


#endif /* FRAME_DISP_IF_H_GUARD */
