#ifndef FRAMEDATA_H_GUARD
#define FRAMEDATA_H_GUARD

#include <map>
#include "ha6_notes.h"
#include <string>
#include <vector>
#include <cstdint>
#include <iosfwd>

#include "hitbox.h"
#include "ha4_raw.h"
#include "han2_raw.h"
#include "ha6_enc.h"
#include <memory>

#include <set>
extern std::set<int> numberSet;
extern int maxCount;

// Layer structure for multi-layer support (UNI AFGX + MBAACC AFGP compatibility)
template<template<typename> class Allocator = std::allocator>
struct Layer {
	// Rendering data (per-layer)
	int spriteId = -1;
	bool usePat = false;
	// AFRT on an AFGX layer. The UNI2/MBTL loader stores AFRT per layer
	// (layer +32, Han6_LoadFrameAF); MBAACC (AFGP) keeps it frame-level in
	// Frame_AF::AFRT.
	bool afrt = false;

	int		offset_y = 0;
	int		offset_x = 0;

	int		blend_mode = 0;

	float rgba[4]{1,1,1,1};

	float rotation[3]{}; //XYZ

	float scale[2]{1,1};//xy

	// AFPL (UNI/MBTL only): render bucket of this layer. The game draws the
	// layer into drawctx bucket[AFPL]: 0 = object priority+256, 1 = 403,
	// 2 = 338, 3 = object+258 (just in front), 4 = object+254 (just behind).
	// Buckets draw in ascending order (MBTL Han6Draw_DrawLayer 0x4A0070).
	int priority = 0;

	// Assignment operator for cross-allocator copying
	template<template<typename> class FromT>
	Layer<Allocator>& operator=(const Layer<FromT>& from) {
		spriteId = from.spriteId;
		usePat = from.usePat;
		afrt = from.afrt;
		offset_y = from.offset_y;
		offset_x = from.offset_x;
		blend_mode = from.blend_mode;
		memcpy(rgba, from.rgba, sizeof(rgba));
		memcpy(rotation, from.rotation, sizeof(rotation));
		memcpy(scale, from.scale, sizeof(scale));
		priority = from.priority;
		return *this;
	}

	// Same-allocator assignment operator (use default memberwise copy)
	Layer<Allocator>& operator=(const Layer<Allocator>& from) = default;
};

// Multi-layer Frame structure (supports both MBAACC and UNI formats)
template<template<typename> class Allocator = std::allocator>
struct Frame_AF_T {
	// Multi-layer rendering data
	std::vector<Layer<Allocator>, Allocator<Layer<Allocator>>> layers;

	// Frame-level properties (not per-layer)

	//Depends on aniflag.
	//If (0)end, it jumps to the number of the sequence
	//If (2)jump, it jumps to the number of the frame of the seq.
	//It seems to do nothing if the aniflag is 1(next).
	int jump = 0;

	int		duration = 0;

	/* Animation action
	0 (default): End
	1: Next
	2: Jump to frame
	*/
	int aniType = 0;

	// Bit flags. First 4 bits only
	unsigned int aniFlag = 0;

	int landJump = 0; //Jumps to this frame if landing.
	//1-5: Linear, Fast end, Slow end, Fast middle, Slow Middle. The last type is not used in vanilla
	int interpolationType = 0;
	int priority = 0; // Default is 0. Used in throws and dodge.
	int loopCount = 0; //Times to loop, it's the frame just before the loop.
	int loopEnd = 0; //The frame number is not part of the loop.

	bool AFRT = false; //Makes rotation respect EF scale.

	// UNI/Dengeki Squirrel script reference values
	int frameId = 0;        // AFID - Frame ID for code reference
	uint8_t param[4] = {0}; // AFPA - 4 separate parameter values (0-255 each)
	bool afjh = false;      // AFJH - UNI jump helper flag

	// Assignment operator for cross-allocator copying
	template<template<typename> class FromT>
	Frame_AF_T<Allocator>& operator=(const Frame_AF_T<FromT>& from) {
		// Copy layers
		layers.resize(from.layers.size());
		for (size_t i = 0; i < from.layers.size(); i++) {
			layers[i] = from.layers[i];
		}

		// Copy frame-level properties
		jump = from.jump;
		duration = from.duration;
		aniType = from.aniType;
		aniFlag = from.aniFlag;
		landJump = from.landJump;
		interpolationType = from.interpolationType;
		priority = from.priority;
		loopCount = from.loopCount;
		loopEnd = from.loopEnd;
		AFRT = from.AFRT;
		frameId = from.frameId;
		memcpy(param, from.param, sizeof(param));
		afjh = from.afjh;
		return *this;
	}

	// Same-allocator assignment operator (use default memberwise copy)
	Frame_AF_T<Allocator>& operator=(const Frame_AF_T<Allocator>& from) = default;
};

struct Frame_AS {
	
	//Acceleration is always set if their corresponding XY speed flags are set.
	//To only set accel, set the add flags with 0 speed. 
	unsigned int movementFlags;
	int speed[2];
	int accel[2];
	int maxSpeedX;

	bool canMove;

	int stanceState;
	int cancelNormal;
	int cancelSpecial;
	int counterType;

	int hitsNumber;
	int invincibility;
	unsigned int statusFlags[2];

	//sinewave thing
	//0 Flags - Similar to ASV0
	//1,2 Distance X,Y
	//3,4 Frames per cycle X,Y
	//5,6 Phases X,Y. Use (0.75, 0) for CCW circles
	unsigned int sineFlags;
	int sineParameters[4];
	float sinePhases[2];
	
	// UNI/Dengeki-specific
	int ascf; // ASCF - counter hit or cancel related flag
};

struct Frame_AT {
	unsigned int guard_flags;
	unsigned int otherFlags;

	int correction;
	//default = 0, is set only if lower
	//1 multiplicative
	//2 subtractive
	int correction_type; 

	int damage;
	int red_damage;
	int guard_damage;
	int meter_gain;

	//Stand, Air, Crouch
	int guardVector[3];
	int hitVector[3];
	int gVFlags[3];
	int hVFlags[3];

	int hitEffect;
	int soundEffect; //Changes the audio

	int addedEffect; //Lasting visual effect after being hit

	// ATNG. MBAACC only uses 1 (hit grab); UNI2/MBTL store a byte (+41)
	// with values up to 65 (bit 0 is tested by Hit_ResolveVector: no KO).
	int hitgrab;

	//Affects untech time and launch vector, can be negative.
	float extraGravity;

	int breakTime;
	int untechTime;
	int hitStopTime; //Default value zero. Overrides common values.
	int hitStop; //From common value list
	int blockStopTime; //Needs flag 16 (0 indexed) to be set

	// UNI/Dengeki-specific damage system parameters
	int damageProration = 100; // ATHH - damage proration percentage (100 = no reduction, 95 = 5% reduction)
	int minDamage;       // ATAM - minimum damage percentage
	int addHitStun;      // ATSA - player stun time added
	int starterCorrection; // ATSH - damage correction if combo starter
	int hitStunDecay[3] = {0,0,0}; // ATC0 - [reduction, combopoint_set, combopoint_SMP_modifier]

	// UNI2/MBTL AT tags (field offsets are the game's 76-byte AT record,
	// Han6_LoadFrameAT: uni2.exe 0x4C6CB0, MBTL.exe 0x4A8B00).
	// ATS1..ATS6: compact hit stop preset. They write the same field as ATSP
	// (+42); every shipped file that has one also has a later ATSP, which
	// wins. Kept as written so saving doesn't drop or merge it.
	int hitStopLegacy = 0;
	int atrf = 0;        // ATRF (+47, byte): observed 25/100/200 (UNI2 chr008/009/011/022)
	int atbc = 0;        // ATBC (+52, word): observed 30 (UNI2 chr005/chr017)
	int atvd = 0;        // ATVD (+68, word): attack power % override; replaces the attacker's damage rate when > 0 (MBTL Hit_ComputeDamage_ATVDRateOverride 0x50CCD0)
};

struct Frame_EF {
	int		type;
	int		number;
	int		parameters[12];
};

// UNI2/MBTL read up to 10 IFPR parameters (IF record 0x2C = type + 10 ints;
// Han6_LoadFrameIF uni2.exe 0x4C7490 skips any beyond the 10th). MBAACC
// files use at most 9. Keep this in step with kMaxIfParams.
constexpr int kMaxIfParams = 10;
constexpr int kMaxEfParams = 12;
struct Frame_IF {
	int		type;
	int		parameters[kMaxIfParams];
};

// Helper function for copying vector contents (for EF/IF copy operations)
template<typename Type, typename A, typename B>
void CopyVectorContents(A& dst, const B& src)
{
	static_assert(sizeof(typename A::value_type) == sizeof(Type) && sizeof(typename B::value_type) == sizeof(Type), "Vector element types don't match");
	dst.resize(src.size());
	memcpy(dst.data(), src.data(), sizeof(Type)*src.size());
}

template<template<typename> class Allocator = std::allocator>
struct Frame_T {
	Frame_AF_T<Allocator> AF = {};
	Frame_AS AS = {};
	Frame_AT AT = {};

	std::vector<Frame_EF, Allocator<Frame_EF>> EF;
	std::vector<Frame_IF, Allocator<Frame_IF>> IF;

	BoxList_T<Allocator> hitboxes{};

	// Original HA4 (MBAC .DAT) frame bytes; only set for frames loaded from HA4.
	Ha4FrameRaw ha4{};
	// Original HAN2RBO (RBO / GOF2) frame bytes; only set for frames loaded from those formats.
	Han2FrameRaw han2{};
	// HA6 encoding choices as loaded (ha6_enc.h); used by the UNI/MBTL writer.
	Ha6FrameEnc ha6{};

	// Cross-allocator assignment operator
	template<template<typename> class FromT>
	Frame_T<Allocator>& operator=(const Frame_T<FromT>& from) {
		AF = from.AF;
		AS = from.AS;
		AT = from.AT;
		CopyVectorContents<Frame_EF>(EF, from.EF);
		CopyVectorContents<Frame_IF>(IF, from.IF);
		// Manually copy map contents for cross-allocator support
		hitboxes.clear();
		for (const auto& pair : from.hitboxes) {
			hitboxes[pair.first] = pair.second;
		}
		ha4 = from.ha4;
		han2 = from.han2;
		ha6 = from.ha6;
		return *this;
	}

	// Same-allocator assignment operator (deep copy)
	Frame_T<Allocator>& operator=(const Frame_T<Allocator>& from) {
		if (this != &from) {
			AF = from.AF;
			AS = from.AS;
			AT = from.AT;
			EF = from.EF;
			IF = from.IF;
			hitboxes = from.hitboxes;
			ha4 = from.ha4;
			han2 = from.han2;
			ha6 = from.ha6;
		}
		return *this;
	}
};

template<template<typename> class Allocator = std::allocator>
struct Sequence_T {
	// sequence property data
	std::basic_string<char, std::char_traits<char>, Allocator<char>> name;
	std::basic_string<char, std::char_traits<char>, Allocator<char>> codeName;

	int psts = 0;
	int level = 0;
	int flag = 0;
	int pups = 0; // Palette index (UNI: 0=default, 1=_p1.pal, 2=_p2.pal, etc.)

	bool empty = false;
	bool initialized = false;
	bool modified = false;  // Track if this sequence has been edited
	bool usedAFGX = false;  // Track if this sequence used UNI multi-layer format (AFGX) vs MBAACC (AFGP)
	bool usedATV2 = false;  // Track if this sequence used UNI attack format (ATV2) vs MBAACC (ATVV/ATHV/ATGV)

	std::vector<Frame_T<Allocator>, Allocator<Frame_T<Allocator>>> frames;

	// Original HA4 pattern header / name bytes (MBAC .DAT only).
	Ha4SeqRaw ha4{};
	// Original HAN2RBO pattern-table entry / name bytes (RBO / GOF2 only).
	Han2SeqRaw han2{};
	// HA6 pattern encoding as loaded (raw PTT2/PTCN buffers etc., ha6_enc.h).
	Ha6SeqEnc ha6{};

	// Cross-allocator assignment operator
	template<template<typename> class FromT>
	Sequence_T<Allocator>& operator=(const Sequence_T<FromT>& from) {
		name = decltype(name)(from.name.data(), from.name.size());
		codeName = decltype(codeName)(from.codeName.data(), from.codeName.size());
		psts = from.psts;
		level = from.level;
		flag = from.flag;
		pups = from.pups;
		empty = from.empty;
		initialized = from.initialized;
		modified = from.modified;
		usedAFGX = from.usedAFGX;
		usedATV2 = from.usedATV2;
		ha4 = from.ha4;
		han2 = from.han2;
		ha6 = from.ha6;
		frames.resize(from.frames.size());
		for (size_t i = 0; i < from.frames.size(); i++) {
			frames[i] = from.frames[i];
		}
		return *this;
	}

	// Same-allocator assignment operator (deep copy)
	Sequence_T<Allocator>& operator=(const Sequence_T<Allocator>& from) {
		if (this != &from) {
			name = from.name;
			codeName = from.codeName;
			psts = from.psts;
			level = from.level;
			flag = from.flag;
			pups = from.pups;
			empty = from.empty;
			initialized = from.initialized;
			modified = from.modified;
			usedAFGX = from.usedAFGX;
			usedATV2 = from.usedATV2;
			ha4 = from.ha4;
			han2 = from.han2;
			ha6 = from.ha6;
			frames = from.frames;
		}
		return *this;
	}

	Sequence_T() = default;
};

// Typedefs for non-templated use (default std::allocator)
using Layer_Type = Layer<std::allocator>;
using Frame_AF = Frame_AF_T<std::allocator>;
using Frame = Frame_T<std::allocator>;
using Sequence = Sequence_T<std::allocator>;

struct Command {
	int id;
	std::string input;      // e.g., "41236C", "6+A+B"
	std::string comment;    // UTF-8 (converted from the file's CP932), e.g. "第七聖典"
	int pattern = -1;       // pattern the command starts
	int teamSolo = 0;       // 0 both, 1 team only, 2 solo only

	Command() : id(-1) {}
};

struct Ha4Container; // framedata_ha4.h
struct Han2Container; // framedata_han2.h

// Which game's HA6 dialect a character uses. Detected per file when it is
// loaded (DetectHa6Game) and overridable per file (View > Game format).
// UNI = UNI2 (5 AFGX layers). UNIB (UNDER NIGHT IN-BIRTH, 3 layers) and MBTL
// (3 layers) share the layer count; UNIB is told apart by PSTS/PLVL, the
// MBTL-only AFJH/ATHH/ATC0 tags and the file naming. UNIST is never
// auto-detected (no data checked); it saves like UNI2.
enum class Ha6Game { Auto = 0, MBAACC = 1, UNI = 2, MBTL = 3, UNIB = 4, UNIST = 5 };
const char* Ha6GameName(Ha6Game g);
bool Ha6GameIsUni(Ha6Game g);          // any AFGX/ATV2 dialect
int Ha6GameLayerCount(Ha6Game g);      // AFGX layers the game reads (1 for MBAACC)
// How the game's frame step treats an AF aniType/aniFlag pair (traced 2026-10-17):
//  UNI2 1.42 AnimState_AdvanceTick_ComputeNext 0x4BD1C0 / MBTL 25646393 ObjMotion_AdvanceTick 0x49FD00:
//    0 go to pattern, 1 next frame, 2 go to frame / loop, 3 End (hold the frame, the tick stops, the
//    ended flag is raised), anything else holds the frame.
//  MBAACC: the HA6 loader (HA6_ParseAnimationFrameChunks 0x409489) rewrites AFFL 3 -> type 1 | flag 1,
//    4 -> type 2 | flag 1, 5 -> type 2 | flag 2; Character_AdvanceFrameByAniFlag 0x461150 then reads 0..2.
struct EngineAniStep { int type; unsigned flags; };
EngineAniStep EngineAniStepFor(Ha6Game g, int aniType, unsigned aniFlag);
// AF animation-flag (AFFE) bits the game reads. UNI2/MBTL: bits 0-3 in the frame step plus bit 7 in
// AnimState_FillDrawInterpCtx (UNI2 0x431E2B, MBTL 0x42A6DB). MBAACC: bits 0-3 (landing bit 0 in
// Character_ApplyLandingFrameJump 0x461726). UNIB/UNIST: not traced, 0 (show the raw value).
unsigned AniFlagBitsRead(Ha6Game g);
// Label for AFFE bit `bit` (nullptr when the game does not read it).
const char* AniFlagBitLabel(Ha6Game g, int bit);
// Command-line default (--game). Applies to files with no per-file override.
extern Ha6Game g_ha6GameOverride;

template<template<typename> class A> struct Sequence_T;
// Detects the dialect of loaded HA6 data. `path` (any file of the stack) only
// breaks the 3-layer UNIB/MBTL tie when no tag decides it.
Ha6Game DetectHa6Game(const std::vector<Sequence_T<std::allocator>>& seqs, const std::string& path);

// What converting pasted data to a file's dialect changed (D13).
struct Ha6ConvertReport {
	Ha6Game to = Ha6Game::Auto;
	bool adopted = false;          // the file was empty: it took the pasted dialect instead
	int patterns = 0;              // patterns converted
	int frames = 0;                // frames that changed
	int layersDropped = 0;         // AFGX layers past the game's count (or past layer 0 for MBAACC)
	int spriteLayersDropped = 0;   //   ... of which had a sprite
	int mbaaccFieldsCleared = 0;   // frames that lost MBAACC-only AT fields (VS/guard damage, circuit break, extra gravity)
	int uniFieldsCleared = 0;      // frames that lost UNI/MBTL-only fields (AFID, AFPA, AFJH, AFPL, ASCF, UNI AT tags)
	bool changed() const { return patterns || frames || adopted; }
	void add(const Ha6ConvertReport& o) {
		patterns += o.patterns; frames += o.frames; layersDropped += o.layersDropped;
		spriteLayersDropped += o.spriteLayersDropped; mbaaccFieldsCleared += o.mbaaccFieldsCleared;
		uniFieldsCleared += o.uniFieldsCleared; adopted |= o.adopted; if (o.to != Ha6Game::Auto) to = o.to;
	}
};

// BaseData PFLG&1 template merge (D17), as Han6_MergeTemplatePattern_PFLG
// (uni2.exe 0x4C4B40, MBTL.exe 0x4A6A00) does it: the result keeps the
// template's frames (count, timing, AS, AT, EF, IF); for each frame up to the
// smaller count it takes the character's per-layer usePat/sprite/AFOF and
// hurt boxes, and its attack boxes on frames where the template has an AT
// block. The pattern flags become the character's.
Sequence_T<std::allocator> MergeTemplatePattern(const Sequence_T<std::allocator>& tmpl,
	const Sequence_T<std::allocator>& chr, int layerCount);

// Byte positions of the CG sprite ids (AFGP / AFGX) of an HA6 file, recorded while it loads when a sink is installed:
// the CG manager rewrites ids in place so every other byte of the file stays as shipped (cgm/cgm_project.cpp).
struct Ha6SpriteRefSink { const char *base = nullptr; std::vector<std::pair<uint32_t, int>> refs; };   // (file offset of the id, usePat)
extern thread_local Ha6SpriteRefSink *g_ha6SpriteRefSink;

class FrameData {
private:
	unsigned int	m_nsequences;

public:

	bool		m_loaded;
	std::vector<Sequence> m_sequences;
	// Changes (to a process-unique value) on load/free and in mark_modified().
	// Caches keyed on pattern data (e.g. the preview simulator) compare it.
	uint64_t	dataVersion = 0;
	// Patterns passed to mark_modified() since the undo manager's last commit (its dirty feed, undo_manager.h).
	// Capped: a full feed makes the next commit compare the whole document.
	std::vector<int> undoDirtyFeed;
	static constexpr size_t kUndoDirtyFeedCap = 4096;
	std::vector<Command> m_commands;
	std::string m_commandsPath;     // _c.txt the command table came from (empty = none)
	uint64_t m_commandsVersion = 0; // bumped whenever m_commands is rebuilt (caches of command follow-ups)

	// Set when the data came from an MBAC Hantei4 .DAT (header, parts and CG
	// blobs). save() writes HA4 for such data unless the target is *.ha6.
	std::shared_ptr<Ha4Container> m_ha4;
	bool isHA4() const { return (bool)m_ha4; }
	// Set when the data came from a French-Bread HAN2RBO file (RBO .DAT/.DT2, GOF2 .DT2).
	std::shared_ptr<Han2Container> m_han2;
	bool isHan2() const { return (bool)m_han2; }

	// Stacked loads (a .txt with several HA6 files): which file supplied each
	// pattern, and which file index this character saves to. With an own file
	// set, save() writes only the patterns that came from it plus the ones
	// edited this session; patterns inherited from the other files in the
	// stack are not baked into it (issue #71). -1 = write everything.
	// Editor annotations (issue #58), stored beside the save target.
	Ha6Notes notes;

	std::vector<int> m_origin;
	// Per loaded file: name/flag-only entries that did not replace a pattern
	// already defined by an earlier file (written back to that file on save).
	std::vector<std::map<unsigned int, Sequence>> m_stubs;
	int m_loadIndex = -1;
	// Dialect detected when the data was loaded (D13: pasting never changes
	// it) and the per-file override (View > Game format).
	mutable Ha6Game m_detected = Ha6Game::Auto;
	Ha6Game m_gameOverride = Ha6Game::Auto;
	std::string m_sourcePath;     // first file loaded (detection naming hints)
	// BaseData PFLG&1 templates that a fill-only file had for slots this
	// character already defines (the game merges them, D17).
	std::map<unsigned int, Sequence_T<std::allocator>> m_templates;
	int m_ownFile = -1;
	void setOwnFile(int fileIndex) { m_ownFile = fileIndex; }
	// Save target of a project .txt's [DataFile] list: the highest-indexed
	// file that is not shared data ("../" path or BaseData). See ini.cpp.
	static int StackSaveTarget(const std::vector<std::string>& names);
	int ownFile() const { return m_ownFile; }
	// Number of patterns a save would take from other files in the stack.
	int inheritedPatternCount() const;

	void initEmpty(unsigned int count = 1000);
	// Grow the pattern table to at least `count` slots (never shrinks).
	void ensureSequenceCount(unsigned int count) {
		if (count <= m_nsequences) return;
		m_nsequences = count;
		m_sequences.resize(count);
		if (m_origin.size() < count) m_origin.resize(count, -1);
	}
	// patch: overlay onto what is loaded. fillOnly (with patch): only fill
	// slots that have no content yet (fallback files, e.g. UNI BaseData).
	bool load(const char *filename, bool patch = false, bool fillOnly = false);
	bool save(const char *filename);  // Atomic; returns false on failure, never mutates data
	bool save_modified_only(const char *filename);  // Save only modified sequences (atomic)
	bool save_merged(const char *filename);  // Whole merged stack, ignoring the own-file filter (atomic)
	bool load_commands(const char *filename); // cmdfile/cmd_framedata.cpp

	//Probably unnecessary.
	//bool load_move_list(Pack *pack, const char *filename);

	int get_sequence_count();
	//True if the data is UNI/MBTL-style (modern French-Bread HA6: ATV2/AFGX),
	//after the manual override. Relabels fields whose meaning differs from
	//MBAACC (issue #74) and picks the writer for new patterns.
	bool usesUniFormat() const;
	//Detected dialect (ignores the override) and the effective one.
	Ha6Game detectedGame() const;
	Ha6Game game() const;
	void setGameOverride(Ha6Game g) { m_gameOverride = g; }
	Ha6Game gameOverride() const { return m_gameOverride; }
	//True when no pattern has frames yet (a new file adopts pasted data's dialect).
	bool hasNoFrames() const;
	//D13: make pasted data valid for this file's dialect instead of letting it
	//switch the whole file. Returns what changed (for the paste notice).
	Ha6ConvertReport conformPasted(Sequence_T<std::allocator>& seq);
	Ha6ConvertReport conformPasted(Frame_T<std::allocator>& frame);
	Ha6ConvertReport conformPastedAT(Frame_AT& at) const;
	//D17: the BaseData template the game merges into pattern n (null if none).
	const Sequence_T<std::allocator>* templateFor(int n) const;
	//Number of AFGX layers the game draws (UNI2 5, MBTL 3; 1 for MBAACC).
	int gameLayerCount() const;
	//Boxes on a usePat (parts) frame are in half-pixel units in MBAACC/MBAC:
	//MBAA Hitbox_TransformCoordinatesToWorld 0x4196E0 shifts them <<7 instead
	//of <<8 (mbacPC Actor_BoxToWorldRect 0x440750 the same), so they draw at
	//0.5 in CG-pixel space. 1.0 for CG frames and for UNI/MBTL/HAN2 data.
	bool patBoxesHalfScale() const { return !m_han2 && !usesUniFormat(); }
	float boxDisplayScale(const Frame &f) const {
		return (patBoxesHalfScale() && !f.AF.layers.empty() && f.AF.layers[0].usePat) ? 0.5f : 1.f;
	}
	//AFGX layer count the writer pads new UNI frames to (0 = MBAACC writer).
	int uniLayerCountForSave() const;

	Sequence* get_sequence(int n);
	std::string GetDecoratedName(int n);
	Command* get_command(int id);
	void mark_modified(int sequence_index);

	void Free();

	FrameData();
	~FrameData();
};

// D16: layer-aware frame tools (UI-free, unit tested).
enum class LayerPaste { SpriteDuration, Offset, Rotation, Scale, ColorBlend, AllTransforms };
// Copies `what` from layer `layer` of `src` (layer < 0: every layer src has)
// to the same layer id of frames first..last of `seq`, creating missing
// layers (sprite -1) up to that id. Rotation also copies the layer's AFRT and
// the frame AFRT (MBAACC keeps AFRT per frame, UNI2/MBTL per layer).
void PasteLayerRange(Sequence& seq, const Frame& src, int first, int last, int layer, LayerPaste what);
// Deletes layer idx. UNI files keep the other layers' ids (and so their draw
// order): a middle layer is cleared to sprite -1 and only a trailing layer is
// removed. Returns the layer to select afterwards.
int DeleteLayerKeepIds(Frame_AF& af, int idx, bool uni);

// uniLayerCount > 0: the file is UNI/MBTL (that many AFGX layers); patterns
// without format flags (new ones) are then written in that dialect too.
void WriteSequence(std::ostream &file, const Sequence *seq, int uniLayerCount = 0);

#endif /* FRAMEDATA_H_GUARD */
