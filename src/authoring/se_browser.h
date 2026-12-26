#ifndef AUTHORING_SE_BROWSER_H_GUARD
#define AUTHORING_SE_BROWSER_H_GUARD

// "Sound effects" window (MBAACC): a character's data\<c>_SeList.txt slots (NNN = name // comment) with the
// se\battle_se\<name>.wav each one plays, read loose first and then from the .p archives the way the game does.
// The first entry of the list is the universal bank, se\normal_se\SE000..SE199, which has no SeList (#167). Each sound is
// read as .ogg first, then .wav, in the game's order (LoadSoundEffectFile, MBAA.exe 0x4DD8C0).
// Play, level (peak dBFS), length; edit a slot's name or comment in place; replace a .wav. Writes go to an output
// folder (the install, or a mod project's files folder) as loose files, never into the .p archives.

#include "../background/bg_project.h" // bg::TextIni
#include "../mbaacc_pack.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sebrowse {

struct WavInfo {
	bool ok = false;
	int channels = 0, rate = 0, bits = 0;
	double seconds = 0.0;
	double peakDb = -120.0; // 16-bit PCM only
};
// Parses a RIFF/WAVE buffer (fmt + data chunks).
WavInfo InspectWav(const std::vector<uint8_t>& bytes);

class Window {
public:
	bool open = false;
	bool openGame(const std::string& gameDirUtf8, std::string* error);
	void draw();
	const std::string& game() const { return m_game; }
	// Effect 9 preview (#167): plays sound `id` of the universal bank, or of the character whose data file is
	// `characterFile` ("arc_0.txt"). Reads the archives of `gameDirUtf8` on first use. Empty result = playing, else why not.
	std::string playById(const std::string& gameDirUtf8, const std::string& characterFile, bool universal, int id);

private:
	struct Slot {
		std::string key;     // "005"
		std::string name;    // "Arc_B0AA004"
		std::string comment; // UTF-8
		std::string rel;     // "se/battle_se/Arc_B0AA004.wav"
		std::string source;  // "loose" / "0005.p" / "" (missing)
		WavInfo info;
	};
	// Loose file under the game dir, then the packs (highest-numbered first). Empty source = not found.
	bool readGameFile(const std::string& rel, std::vector<uint8_t>& out, std::string* source) const;
	// A sound by its extensionless path: .ogg, else .wav, as WAVE bytes (an .ogg is decoded).
	bool readSound(const std::string& stem, std::vector<uint8_t>& wav, std::string* rel, std::string* source) const;
	bool selectCharacter(size_t i);
	bool selectUniversal();
	void rebuildSlots();
	void fillSlot(Slot& s) const;
	const char* folder() const { return m_universal ? "normal_se" : "battle_se"; }
	bool play(const std::string& stem);

	std::vector<mbpack::Archive> m_packs; // opened once per game, highest-numbered first
	std::string m_game, m_outDir, m_status;
	bool m_statusError = false;
	std::vector<std::string> m_chars; // "arc" for data\arc_SeList.txt
	int m_current = -1;
	bool m_universal = false;         // the normal_se bank is shown (m_current is -1 then)
	int m_editRow = -1, m_editColumn = -1;   // the cell being edited (double click)
	bool m_editFocus = false;
	bg::TextIni m_list;
	std::string m_listSource;
	std::vector<Slot> m_slots;
	std::vector<uint8_t> m_playing; // PlaySound(SND_MEMORY) needs the bytes alive while it plays
	std::string m_filter;
};

} // namespace sebrowse

#endif
