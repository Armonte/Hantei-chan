#ifndef MAINPANE_H_GUARD
#define MAINPANE_H_GUARD
#include <functional>
#include "draw_window.h"
#include "framedata.h"
#include "render.h"
#include <string>
#include <list>
#include <vector>
#include "pattern_refs.h"

//This is the main pane on the left
class MainPane : public DrawWindow
{
public:
	MainPane(Render* render, FrameData *frameData, FrameState &fs);
	// Drawn under the pattern fields: the script lines that use this pattern (set by the main frame with the Script panel).
	static inline std::function<void(FrameData*, int pattern)> drawScriptRefs;
	void Draw();
	void DrawPatternList();
	void DrawPatternListBody();

	void RegenerateNames();
	// "Hide empty patterns" (gSettings.hideEmptyPatterns/hideFramelessPatterns): the two checkboxes, drawn in the
	// Pattern combo and above the pattern list; PatternHidden is the filter every pattern list applies.
	void DrawHideEmptyToggles();
	bool PatternHidden(int n);
	// Character diff (char_diff.h Marks): "show only changed patterns" filter and the row colour of a differing pattern.
	bool HiddenByDiff(int n) const;
	bool PushDiffColor(int n) const;

	// Pattern name search
	bool showPatternSearch = false;  // Popup window visibility
	bool showPatternSearchBar = true;  // Search bar visibility (always visible when enabled)
	int patternListShown = -1;         // left pane pattern list: the pattern its selection last followed (scrolls only on change)

private:
	bool copyThisFrame = true;
	std::string *decoratedNames;

	// UTF-8 buffers for text editing (ImGui expects UTF-8)
	std::string nameEditBuffer;
	std::string noteEditBuffer;
	std::string codeNameEditBuffer;

	struct SequenceWId {
		int id;
		Sequence seq;
	};
	std::list<SequenceWId> patCopyStack;
	void PopCopies();

	// Range paste
	int ranges[2] = {0, 0};
	int pasteFramesAt = 0;   // "Paste before frame N"
	bool rangeWindow = false;

	// Landing frame tools
	int landingFrameValue = 0;

	// "References" popup (issue #142): who jumps to / spawns / queues a pattern
	// (patrefs::Find, the same scan as Windows > Pattern manager).
	std::vector<patrefs::Ref> patRefs;
	int patRefsFor = -1;
	uint64_t patRefsVersion = 0;
	// A reference clicked in the popup: applied at the top of the next Draw so
	// this frame keeps drawing the pattern it started with.
	int pendingJumpPattern = -1;
	int pendingJumpFrame = 0;
	// Clear pattern dialog (#141): the pattern it was opened for and the references to it.
	int clearTarget = -1;
	size_t clearRefCount = 0;
};

#endif /* MAINPANE_H_GUARD */
