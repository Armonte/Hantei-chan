#ifndef FRAMESTATE_H_GUARD
#define FRAMESTATE_H_GUARD

#include "framedata.h"
#include "preview_sim.h"
#include "position_selection.h"
#include "hitbox.h"
#include "enums.h"
#include <linear_allocator.hpp>
#include <vector>
#include <set>
#include <map>
#include <memory>
#include <glm/vec4.hpp>

#include "copy_data.h"

// Spawned pattern visualization data
struct SpawnedPatternInfo {
	int effectIndex;      // Which effect spawned this
	int effectType;       // Effect type (1, 3, 8, 11, 101, 111, 1000)
	bool usesEffectHA6;   // True if type 8 (pulls from effect.ha6)
	bool isPresetEffect;  // True if type 3 (preset procedural effect, not pattern)
	int patternId;        // Pattern to spawn (or preset number for type 3)
	int offsetX, offsetY; // Position offset
	int flagset1;         // Spawn behavior flags
	int flagset2;         // Child property flags
	int angle;            // Rotation angle (clockwise, 10000 = 360°)
	int projVarDecrease;  // Projectile variable decrease on despawn
	int randomRange;      // For effect types 11/111

	// Parent frame tracking (stateless approach)
	int parentFrame;      // The parent frame where this spawn effect exists
	int parentPatternId;  // Pattern containing the authored spawn effect

	// Hierarchy tracking (for recursive spawn trees)
	int depth;                          // 0 = direct child, 1 = grandchild, 2 = great-grandchild, etc.
	int parentSpawnIndex;               // Index in spawnedPatterns array (-1 for root-level spawns)
	std::vector<int> childSpawnIndices; // Indices of children in spawnedPatterns array

	// Timeline tracking
	int absoluteSpawnFrame;             // Global frame when this spawns (relative to main pattern frame 0)
	int spawnTick;                      // Actual game tick when this spawns (sum of parent frame durations)
	int patternFrameCount;              // Total frames in the spawned pattern's sequence
	int lifetime;                       // Calculated frames this lives (respects aniType)
	bool isRecursive;                   // True if pattern spawns itself (cycle detected)

	// Visualization state
	bool visible;         // Show/hide this spawned pattern
	float alpha;          // Transparency (0.0 - 1.0)
	glm::vec4 tintColor;  // RGB tint color

	// MBTL move-script spawns (chrXXX_mv_N.txt), see mv_script.h. These have
	// no ha6 EF effect backing them (effectIndex stays -1).
	bool isScriptSpawn;
	std::string scriptSource;  // file:line + snippet the spawn was parsed from

	SpawnedPatternInfo() :
		effectIndex(-1), effectType(0), usesEffectHA6(false), isPresetEffect(false), patternId(-1), offsetX(0), offsetY(0),
		flagset1(0), flagset2(0), angle(0), projVarDecrease(0), randomRange(0),
		parentFrame(0), parentPatternId(-1),
		depth(0), parentSpawnIndex(-1),
		absoluteSpawnFrame(0), spawnTick(0), patternFrameCount(0), lifetime(0), isRecursive(false),
		visible(true), alpha(0.6f), tintColor(0.5f, 0.7f, 1.0f, 1.0f),
		isScriptSpawn(false) {}
};

// Active spawn instance (created during animation when spawn effects fire)
struct ActiveSpawnInstance {
	int spawnTick;                // Game tick when this instance was created
	int patternId;                // Pattern being spawned (or preset number for type 3)
	bool usesEffectHA6;           // Whether to use effect.ha6 or main character data
	bool isPresetEffect;          // True if type 3 (preset procedural effect)
	int offsetX, offsetY;         // Spawn position offsets
	int flagset1, flagset2;       // Spawn flags
	int angle;                    // Rotation
	int projVarDecrease;          // Projectile variable
	int parentFrame;              // Frame in the parent pattern that spawned this (stable identity for viz matching)
	glm::vec4 tintColor;          // Visualization tint
	float alpha;                  // Visualization alpha

	// Animation state (for proper frame-by-frame animation with loop/goto support)
	int currentFrame;             // Current frame index in the spawned pattern
	int frameDuration;            // Ticks elapsed in the current frame
	int loopCounter;              // Remaining loop iterations (for aniType 2)
	int previousFrame;            // Track previous frame for nested spawn detection

	// Z-priority tracking (persistent across frames - ZP=0 means "keep current")
	int currentZPriority;         // Current z-priority (updated only when frame has non-zero ZP)

	ActiveSpawnInstance() :
		spawnTick(0), patternId(-1), usesEffectHA6(false), isPresetEffect(false),
		offsetX(0), offsetY(0), flagset1(0), flagset2(0),
		angle(0), projVarDecrease(0), parentFrame(-1),
		tintColor(0.5f, 0.7f, 1.0f, 1.0f), alpha(0.6f),
		currentFrame(0), frameDuration(0), loopCounter(0), previousFrame(-1),
		currentZPriority(0) {}
};

// Visualization settings
struct VisualizationSettings {
	bool showSpawnedPatterns;    // Master toggle
	bool showPresetEffects;       // Show Effect Type 3 preset effects
	bool presetEffectsAllFrames;  // Show Type 3 on all frames (vs spawn frame only)
	bool autoDetect;              // Auto-detect from effects
	bool showOffsetLines;         // Show lines from parent to spawned
	bool showLabels;              // Show pattern ID labels
	bool animateWithMain;         // Sync animation with main pattern
	bool enableTint;              // Enable color tinting for spawned patterns
	float spawnedOpacity;         // Global opacity multiplier
	bool showSpawnedBoxes;        // Draw spawned actors' boxes (outline only); off: only the edited frame's boxes

	// Timeline settings
	bool showTimeline;            // Show timeline view
	int timelineZoom;             // Frames per unit

	VisualizationSettings() :
		showSpawnedPatterns(true), showPresetEffects(true), presetEffectsAllFrames(false),
		autoDetect(true), showOffsetLines(true), showLabels(true),
		animateWithMain(true), enableTint(false), spawnedOpacity(1.0f), showSpawnedBoxes(false),
		showTimeline(false), timelineZoom(1) {}
};

struct FrameState
{
	// Per-view grab-preview controls; persisted with the project views.
	bool opponentEnabled = false, opponentFollow = false;
	std::string opponentTargetPath, opponentStatus;
	bool opponentSettingsRequested=false, opponentOnion=false;
	bool opponentSeparatePool=false;
	bool opponentPoolInitialized=false;
	bool opponentReleaseVectors=false, opponentReleaseGround=true, opponentVectorLoadTried=false;
	float opponentOpacity=1.f;
	std::string opponentCatalogRoot;
	std::string opponentFailedPath;
	std::vector<std::string> opponentRoster, opponentCyclePool;
	int pattern;
	int frame;
	int spriteId;
	int selectedLayer = 0;  // Track currently selected layer in UI
	bool rangeAllLayers = false; // range paste tools: every layer instead of selectedLayer (D16)
	std::string pasteNotice; // last paste conversion notice (D13), shown in the main pane
	int scriptOpenTrees = 0; // --ui-script 'opentrees N': 1 open the frame data trees, 2 only Animation data (evidence shots)

	// Animation playback
	bool animating = false;
	bool playbackLoop=true, playbackFinished=false, authoredInspection=false;
	int authoredOffset=0;
	bool absoluteScrub=false; // views seed it from gSettings.absoluteScrubDefault (0.1.2: simulated)
	positionpick::Selection positionSelection;
	bool positionSettingsRequested=false, positionSettingsOpen=false;
	bool positionHandleHover=false, positionHighlight=true;
	int positionFeedbackCount=0;
	int routeStart=0, routePattern=-1;
	struct { int pattern=-1,frame=-1; uint64_t version=0; } routeChecked; // inspected state the route was last matched to
	bool playAllRoutes=false;
	std::vector<preview::DiscoveredRoute> discoveredRoutes;
	FrameData* routeData=nullptr;
	FrameData* routeEffects=nullptr;
	uint64_t routeVersion=0, routeEffectVersion=0;
	preview::Options routeOptions;
	void DiscoverPaths(FrameData* data,FrameData* effects);
	void SelectPath(FrameData* data,FrameData* effects,int start);
	bool AdvanceRoute(FrameData* data,FrameData* effects);
	int AuthoredTick(FrameData* data) const;
	// The simulated tick the viewport (spawned actors, preset markers, position tool) shows. Playback / timeline
	// scrub: currentTick. An inspected state (frame stepping, keyframe click): its authored tick in absolute scrub,
	// else InspectedRuntimeTick, so the effects alive in that state are drawn (#123).
	int PreviewTick(FrameData* data) const;
	int InspectedRuntimeTick(FrameData* data) const;
	void ScrubTimeline(FrameData* data,FrameData* effects,int tick);
	void InspectState(FrameData* data,int state,int offset=0);
	void SeekTimelineTick(FrameData* data,FrameData* effects,int tick,const char* origin);
	int animeSeq = 0;
	int currentTick = 0;  // Actual game ticks elapsed (accounts for frame durations)
	int previousFrame = -1;  // Track previous frame for spawn detection

	// Spawned pattern visualization (static tree for UI)
	std::vector<SpawnedPatternInfo> spawnedPatterns;
	VisualizationSettings vizSettings;
	int selectedSpawnedPattern = -1;  // Currently selected in UI
	bool forceSpawnTreeRebuild = false;  // Set by undo/redo to force rebuild

	// Legacy per-view spawn instances. The viewport now renders spawns from
	// previewSim; this stays only so older call sites that clear it compile.
	std::vector<ActiveSpawnInstance> activeSpawns;

	// Cached tick simulator (preview_sim.h): the single source of truth for
	// the root flow and spawned actors at a tick. Shared by the viewport,
	// playback and timeline; onion skin / export / detached views query it
	// with getStateAt(tick). Bind once per use with BindPreviewSim().
	std::shared_ptr<preview::PreviewSim> previewSim;
	preview::Options previewOptions;
	preview::PreviewSim& BindPreviewSim(FrameData* mainData, FrameData* effectData);

	// PatEditor state (for .pat file editing)
	RenderMode renderMode = DEFAULT;
	int partSet = 0;           // Current part set index
	int partProp = 0;          // Current part property index
	int partCutOut = 0;        // Current cut-out index
	int partShape = 0;         // Current shape index
	int partGraph = 0;         // Current texture index
	int framePatEditor = 0;    // Current frame in PatEditor animation tool
	// French-Bread PAT editor: rectangle selected on the sprite sheet with the mouse (sheet pixels: x, y, w, h)
	int sheetSel[4]{};
	bool sheetSelValid = false;
	bool sheetSelecting = false;
	float sheetSelAnchor[2]{}, sheetSelCur[2]{};   // world coordinates of the drag
	bool showPoseBasePoint = true;                  // draw the pose base point cross
	Sequence_T<std::allocator> animationSequence;  // Animation sequence for PatEditor preview
	Sequence_T<std::allocator> previewSequence;     // Backup of original sequence before preview

	// Shared memory clipboard for cross-instance copy/paste
	CopyData *copied;

	// UI scroll state (preserved when switching views)
	float rightPaneScrollY = 0.0f;
	float leftPaneScrollY = 0.0f;

	FrameState();
	~FrameState();

private:

	// MBTL move-script spawn schedule for previewSim (rebuilt on change)
	std::vector<preview::ScheduledSpawn> scriptSchedule;
	FrameData* scheduleData = nullptr;
	int schedulePattern = -1;
	uint64_t scheduleVersion = ~0ull;
};

// Spawn-tree entry (right pane list) that an authored spawn source maps to,
// for per-entry visibility/alpha/tint. Null when there is none.
const SpawnedPatternInfo* FindSpawnTreeEntry(const std::vector<SpawnedPatternInfo>& tree,
	int srcPattern, int srcFrame, int srcEffectIndex, bool effectHa6, bool isScript, int pattern);

// Utility function to parse spawned patterns from effects (single frame)
std::vector<SpawnedPatternInfo> ParseSpawnedPatterns(const std::vector<Frame_EF>& effects, int parentFrame, int parentPatternId = -1);

// First tick at which the runtime flow (engine loop rules, native IFs; runtime
// IFs assumed false) enters frameNum; falls back to the authored start tick
// (sum of earlier durations) for frames the flow never reaches.
int CalculateTickFromFrame(class FrameData* frameData, int patternId, int frameNum);

// Find loop period by detecting cycles (returns to previously seen frames)
int FindLoopPeriod(class FrameData* frameData, int patternId, int maxTicks = 10000);

// Ticks a spawned actor may keep the preview going after the root pattern ended (1 s at 60 fps).
constexpr int kPlaybackTailTicks = 60;
// Last tick of the preview playback / simulated timeline (looping playback wraps after it, issue #124):
// - the root ends: when every spawned actor is gone, but at most kPlaybackTailTicks after the root's end (an effect
//   that lives for seconds or loops forever no longer keeps the replay waiting until the 1800-tick horizon);
// - the root loops: three root loops (at least 240 ticks), the span the timeline shows.
// Clamped to the simulator's horizon.
int PlaybackEndTick(preview::PreviewSim& sim, class FrameData* frameData, int patternId);

// Recursive function to build full spawn tree
void BuildSpawnTreeRecursive(
	class FrameData* mainFrameData,
	class FrameData* effectFrameData,
	int patternId,
	bool usesEffectHA6,
	int parentSpawnIndex,
	int depth,
	int absoluteSpawnFrame,
	int absoluteSpawnTick,
	int accumulatedOffsetX,
	int accumulatedOffsetY,
	std::vector<SpawnedPatternInfo>& allSpawns,
	std::set<int>& visitedPatterns);

#endif /* FRAMESTATE_H_GUARD */
