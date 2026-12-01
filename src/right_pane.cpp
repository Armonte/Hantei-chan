#include "frame_disp/frame_disp_common.h"
#include "right_pane.h"
#include "i18n.h"
#include "frame_disp.h"
#include "paste_notice.h"
#include "ui/compact_inspector.h"
#include <imgui.h>
#include <imgui_stdlib.h>

// --ui-script `framenodes MASK` (1 Attack data, 2 Effects, 4 Conditions; 0 = normal): hold those nodes
// open so a scripted capture shows the frame's AT/EF/IF records (startup_args.cpp). Never set by normal use.
int gUiScriptOpenFrameNodes = 0;
static void ScriptOpenNode(int bit) { if (gUiScriptOpenFrameNodes & bit) ImGui::SetNextItemOpen(true, ImGuiCond_Always); }

void DrawRecordNote(Ha6Notes& notes, const std::string& key);

void RightPane::Draw()
{
	ui::CompactInspectorScope compactScope(gSettings.compactUi);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
	if (gSettings.compactUi) {
		auto* previous=ImGui::FindWindowByName(windowName("Right Pane").c_str());
		const float width=previous?previous->Size.x-32.f:0;
		ImGui::SetNextWindowContentSize(ImVec2(std::max(ui::Em(35),width),0));
	}
	ImGui::Begin(windowName("Right Pane").c_str(), 0, gSettings.compactUi?ImGuiWindowFlags_HorizontalScrollbar:0);
	ImGui::PopStyleVar();

	const bool viewJustChanged=RestorePaneScroll(currState.rightPaneScrollY);

	auto seq = frameData->get_sequence(currState.pattern);
	if(seq)
	{
		int nframes = seq->frames.size() - 1;
		if(nframes >= 0)
		{
			Frame &frame = seq->frames[currState.frame];
			// D17: a BaseData template supplies AT/EF/IF in game.
			const bool templateLocked = frameData->templateFor(currState.pattern) != nullptr;
			if (templateLocked)
				ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.35f, 1.0f), "%s", TXT("BaseData template: attack data, effects and conditions come from the template in game."));
			ImGui::BeginDisabled(templateLocked);
			// The attack record (ATST) is written only for frames that have an
			// attack box; everything else is "null" attack data to the game, no
			// matter what the fields below say. Show which one this frame is (#79).
			const bool atSaved = frame.hitboxes.lower_bound(25) != frame.hitboxes.end();
			const char* atLabel = atSaved ? LBL("Attack data###AttackData")
			                              : LBL("Attack data (null: no attack box)###AttackData");
			if (!atSaved) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			if (currState.scriptOpenTrees) ImGui::SetNextItemOpen(true);
			ScriptOpenNode(1);
			const bool atOpen = ImGui::TreeNode(atLabel);
			if (!atSaved) ImGui::PopStyleColor();
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip(atSaved
					? TXT("This frame has an attack box, so its attack data is saved.")
					: TXT("No attack box on this frame: the attack data is not saved,\n"
					  "and the game treats the frame as having no attack properties.\n"
					  "Add an attack box (25+) to make it active."));
			if (atOpen)
			{
				auto attackClipboard = [&]() {
					auto copy = [&]() {if(ImGui::Button(LBL("Copy AT"))) currState.copied->at=frame.AT;};
					auto paste = [&]() {if(ImGui::Button(LBL("Paste AT"))) {
						frame.AT=currState.copied->at;
						currState.pasteNotice=FormatConvertNotice(frameData->conformPastedAT(frame.AT));
						frameData->mark_modified(currState.pattern);markModified();
					}};
					auto reset = [&]() {if(ImGui::Button(LBL("Reset AT"))) {
						frame.AT=Frame_AT{};frame.AT.correction=100;
						frameData->mark_modified(currState.pattern);markModified();
					} if(ImGui::IsItemHovered()) ImGui::SetTooltip(TXT("Reset every attack field to its default."));};
					copy();ImGui::SameLine();
					if(gSettings.compactUi) {reset();paste();} else {paste();ImGui::SameLine(0,20.f);reset();}
				};
				AtDisplay(&frame.AT,frameData,currState.pattern,[this](){markModified();},attackClipboard);
				if(!gSettings.compactUi) attackClipboard();
				ImGui::TreePop();
				ImGui::Separator();
			}
			// Record annotations (issue #58): shown under each effect/condition
			// header; right-click the header to add or edit one.
			const int notePattern = currState.pattern, noteFrame = currState.frame;
			CurrentRecordNoteHook().draw = [this, notePattern, noteFrame](bool isEffect, int index, int type) {
				DrawRecordNote(frameData->notes, Ha6Notes::RecordKey(notePattern, noteFrame, isEffect, index, type));
			};
			ScriptOpenNode(2);
			if (gSettings.compactUi) ImGui::PushStyleColor(ImGuiCol_Text, ui::EffectsColor);
			const bool effectsOpen = ImGui::TreeNode(LBL("Effects"));
			if (gSettings.compactUi) ImGui::PopStyleColor();
			if(effectsOpen)
			{
				EfDisplay(&frame.EF, &currState.copied->efSingle, frameData, currState.pattern, [this]() { markModified(); }, &currState.copied->efGroup);
				ImGui::TreePop();
				ImGui::Separator();
			}
			ScriptOpenNode(4);
			if (gSettings.compactUi) ImGui::PushStyleColor(ImGuiCol_Text, ui::ConditionsColor);
			const bool conditionsOpen = ImGui::TreeNode(LBL("Conditions"));
			if (gSettings.compactUi) ImGui::PopStyleColor();
			if(conditionsOpen)
			{
				// IF 11/35 command fields follow to the command's pattern (#143).
				CurrentPatternNavigateHook().go = [this](int pattern) {
					currState.animating = false;
					currState.pattern = pattern;
					currState.frame = 0;
					currState.currentTick = 0;
					currState.activeSpawns.clear();
				};
				IfDisplay(&frame.IF, &currState.copied->ifSingle, frameData, currState.pattern, [this]() { markModified(); }, &currState.copied->ifGroup);
				CurrentPatternNavigateHook().go = nullptr;
				ImGui::TreePop();
				ImGui::Separator();
			}
			CurrentRecordNoteHook().draw = nullptr;
			ImGui::EndDisabled(); // templateLocked

			// Spawned Patterns Visualization
			if(ImGui::TreeNode(LBL("Spawned Patterns Visualization")))
			{
				auto& vizSettings = currState.vizSettings;

				// Master toggle
				if(ImGui::Checkbox(LBL("Show spawned patterns"), &vizSettings.showSpawnedPatterns)) {
					// Update visualization when toggled
				}

				ImGui::SameLine();
    if(ImGui::Checkbox("Simulate movement",&currState.previewOptions.simulateMovement)) {
     currState.forceSpawnTreeRebuild=true; if(onModified) onModified();
    }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Optional AS free-flight motion for the character and its spawns. Off keeps static editing origins. No collision, hitstop, homing or stage bounds.");
				if(vizSettings.showSpawnedPatterns)
				{
					ImGui::Checkbox(LBL("Auto-detect from effects"), &vizSettings.autoDetect);
					ImGui::Checkbox(LBL("Show offset lines"), &vizSettings.showOffsetLines);
					ImGui::Checkbox(LBL("Show pattern labels"), &vizSettings.showLabels);
					ImGui::Checkbox(LBL("Show preset effects (Type 3)"), &vizSettings.showPresetEffects);

					// Indented option for preset effects
					if (vizSettings.showPresetEffects) {
						ImGui::Indent();
						ImGui::Checkbox(LBL("Show on all frames"), &vizSettings.presetEffectsAllFrames);
						ImGui::Unindent();
					}

					ImGui::SliderFloat(LBL("Opacity"), &vizSettings.spawnedOpacity, 0.0f, 1.0f, "%.2f");
					ImGui::Checkbox(LBL("Enable color tint"), &vizSettings.enableTint);
					ImGui::Checkbox(LBL("Show spawned boxes (outline)"), &vizSettings.showSpawnedBoxes);

					ImGui::Separator();
					ImGui::Text(TXT("Animation:"));
					if(ImGui::RadioButton(LBL("Sync with main"), vizSettings.animateWithMain)) {
						vizSettings.animateWithMain = true;
					}
					ImGui::SameLine();
					if(ImGui::RadioButton(LBL("Independent"), !vizSettings.animateWithMain)) {
						vizSettings.animateWithMain = false;
					}

					ImGui::Separator();

					// Build recursive spawn tree for entire pattern
					if(vizSettings.autoDetect)
					{
						// Track when pattern changes to rebuild spawn tree
						static int lastPattern = -1;

						auto seq = frameData->get_sequence(currState.pattern);
						bool patternChanged = (lastPattern != currState.pattern);
						bool patternModified = seq && seq->modified;
						bool forceRebuild = currState.forceSpawnTreeRebuild;

						// Rebuild spawn tree when pattern changes OR modified OR forced by undo/redo
						if (patternChanged || patternModified || forceRebuild) {
							currState.spawnedPatterns.clear();
							lastPattern = currState.pattern;
							currState.forceSpawnTreeRebuild = false;

							// Build full recursive spawn tree
							std::set<int> visitedPatterns;
							BuildSpawnTreeRecursive(
								frameData,                // Main character frame data
								effectFrameData,          // Effect.ha6 frame data (can be null)
								currState.pattern,        // Root pattern to analyze
								false,                    // Root pattern is from main character
								-1,                       // No parent (root level)
								0,                        // Depth 0
								0,                        // Starts at absolute frame 0
								0,                        // Starts at tick 0
								0,                        // Accumulated offset X (starts at 0)
								0,                        // Accumulated offset Y (starts at 0)
								currState.spawnedPatterns,
								visitedPatterns);
						}

						// Display spawned patterns as hierarchical tree
						if(!currState.spawnedPatterns.empty())
						{
							ImGui::Text(TXT("Total spawned pattern(s): %d"), (int)currState.spawnedPatterns.size());
							ImGui::Separator();

							// Display only root-level spawns (parentSpawnIndex == -1)
							// Children will be displayed recursively
							int displayNumber = 1;
							for(size_t i = 0; i < currState.spawnedPatterns.size(); i++)
							{
								const auto& sp = currState.spawnedPatterns[i];
								// Skip Effect Type 3 (preset effects) - they don't spawn patterns
								if(sp.isPresetEffect) continue;
								if(sp.parentSpawnIndex == -1)
								{
									DisplaySpawnNode(static_cast<int>(i), displayNumber++);
								}
							}
						}
						else
						{
							ImGui::TextDisabled(TXT("No spawned patterns found"));
						}
					}
					else if(!vizSettings.autoDetect)
					{
						ImGui::TextDisabled(TXT("Auto-detect disabled"));
					}
				}

				ImGui::TreePop();
				ImGui::Separator();
			}
		}
	}

	// Annotation controls follow the editing/visualization controls, never lead them.
	if (seq && !seq->frames.empty()) {
		if (currState.scriptOpenTrees) ImGui::SetNextItemOpen(true);
		if (ImGui::TreeNode(LBL("State note"))) {
			const auto key = Ha6Notes::StateKey(currState.pattern, currState.frame);
			const auto* note = frameData->notes.get(key);
			std::string text = note ? *note : std::string();
			if (ImGui::InputTextMultiline("##state-note", &text, ImVec2(-1, ImGui::GetTextLineHeight() * 4))) {
				frameData->notes.set(key, text);
				markModified();
			}
			ImGui::TreePop();
		}
	}
	// Save scroll position before ending
	if(!viewJustChanged) currState.rightPaneScrollY = ImGui::GetScrollY();

	ImGui::End();
}

// Recursively display a spawn node and its children
void RightPane::DisplaySpawnNode(int spawnIndex, int displayNumber)
{
	if(spawnIndex < 0 || spawnIndex >= currState.spawnedPatterns.size()) {
		return;
	}

	const auto& sp = currState.spawnedPatterns[spawnIndex];

	// Skip Effect Type 3 (preset effects) - they don't spawn patterns
	if(sp.isPresetEffect) return;

	// Get pattern name
	FrameData* sourceData = sp.usesEffectHA6 ? effectFrameData : frameData;
	std::string patternName = sourceData ? sourceData->GetDecoratedName(sp.patternId) : std::to_string(sp.patternId);

	ImGui::PushID(spawnIndex);

	// Color code by depth
	ImVec4 depthColor = ImVec4(sp.tintColor.r, sp.tintColor.g, sp.tintColor.b, 1.0f);
	ImGui::PushStyleColor(ImGuiCol_Text, depthColor);

	// Build tree node label with hierarchy info
	bool hasChildren = !sp.childSpawnIndices.empty();
	const char* recursiveMarker = sp.isRecursive ? TXT(" [RECURSIVE]") : "";

	bool nodeOpen = ImGui::TreeNode("##spawned", TXT("%d. Pattern %s @ frame %d%s%s"),
		displayNumber,
		patternName.c_str(),
		sp.absoluteSpawnFrame,
		hasChildren ? " ↓" : "",
		recursiveMarker);

	ImGui::PopStyleColor();

	if(nodeOpen)
	{
		// Display spawn details
		ImGui::Text(TXT("Depth: %d"), sp.depth);
		ImGui::Text(TXT("Spawned by: Effect %d (type %d%s)"),
			sp.effectIndex,
			sp.effectType,
			sp.usesEffectHA6 ? " - effect.ha6" : "");
		ImGui::Text(TXT("Parent frame: %d"), sp.parentFrame);
		ImGui::Text(TXT("Absolute spawn frame: %d"), sp.absoluteSpawnFrame);
		ImGui::Text(TXT("Pattern frames: %d"), sp.patternFrameCount);

		if(sp.lifetime < 9999) {
			ImGui::Text(TXT("Lifetime: %d frames"), sp.lifetime);
		} else {
			ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.5f, 1.0f), TXT("Lifetime: Looping"));
		}

		ImGui::Text(TXT("Offset: (%d, %d)"), sp.offsetX, sp.offsetY);

		if(sp.randomRange > 0) {
			ImGui::Text(TXT("Random Range: %d"), sp.randomRange);
		}

		if(sp.angle != 0) {
			float degrees = (sp.angle / 10000.0f) * 360.0f;
			ImGui::Text(TXT("Angle: %d (%.1f°)"), sp.angle, degrees);
		}

		// Show key flags
		if(sp.flagset1 & 0x4) {
			ImGui::BulletText(TXT("Follows parent"));
		}
		if(sp.flagset1 & 0x10) {
			ImGui::BulletText(TXT("Camera relative"));
		}
		if(sp.flagset2 & 0x100) {
			ImGui::BulletText(TXT("Relative to opponent"));
		}
		// No real camera/opponent in the editor: preview::ApplyRoundStartStandIn places them.
		if((sp.flagset1 & (0x10 | 0x200 | 0x400)) || (sp.flagset2 & 0x100)) {
			ImGui::TextDisabled(TXT("Preview position is approximate: round-start stand-in (opponent 128 px ahead, camera between)"));
		}

		// Recursively display children
		if(hasChildren)
		{
			ImGui::Separator();
			ImGui::Text(TXT("Children (%d):"), (int)sp.childSpawnIndices.size());
			ImGui::Indent();

			int childDisplayNum = 1;
			for(int childIdx : sp.childSpawnIndices)
			{
				DisplaySpawnNode(childIdx, childDisplayNum++);
			}

			ImGui::Unindent();
		}

		ImGui::TreePop();
	}

	ImGui::PopID();
}


// A note under a record header: its text (like a code comment) and a context
// menu on the header to edit or remove it.
void DrawRecordNote(Ha6Notes& notes, const std::string& key)
{
	const std::string* note = notes.get(key);
	static std::string buf;
	ImGui::PushID(key.c_str());
	if (ImGui::BeginPopupContextItem("##notectx")) {
		if (ImGui::IsWindowAppearing()) buf = note ? *note : std::string();
		ImGui::TextDisabled(TXT("Note (saved beside the HA6, not in it)"));
		ImGui::InputTextMultiline("##note", &buf, ImVec2(360, 80));
		if (ImGui::Button(LBL("Save note"))) { notes.set(key, buf); ImGui::CloseCurrentPopup(); }
		ImGui::SameLine();
		if (note && ImGui::Button(LBL("Remove note"))) { notes.set(key, ""); ImGui::CloseCurrentPopup(); }
		ImGui::SameLine();
		if (ImGui::Button(LBL("Cancel"))) ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	} else if (ImGui::IsItemHovered() && !note) {
		ImGui::SetItemTooltip(TXT("Right-click to add a note"));
	}
	if (note) {
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.35f, 0.65f, 0.35f, 1.0f));
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextUnformatted(("// " + *note).c_str());
		ImGui::PopTextWrapPos();
		ImGui::PopStyleColor();
	}
	ImGui::PopID();
}
