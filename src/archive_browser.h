#ifndef ARCHIVE_BROWSER_H_GUARD
#define ARCHIVE_BROWSER_H_GUARD

// ONE browser for every French-Bread archive and game folder (docs/ux/archive_audit_2026-10-04.md).
//   * Open an archive (.PAC, GOF2 data0x.dat, GOF1 .p, MBAC / MB / PB .p) or a game folder (GOF1 / GOF2 / RBO / MBAACC ...): the game is detected, its archives
//     are mounted (later archives override earlier ones, as the game's own loader does) and listed together with the loose files.
//   * Selecting an entry previews it in place (images, CG banks with palettes and frame list, EX3, characters with a thumbnail and facts, text, hex): nothing is extracted.
//   * Double click / Enter opens the entry in the proper editor straight from the archive; Save writes back into the archive with a .bak.
//   * Extract is an optional action (selected entries or everything, to a folder you choose).
// Decoding, thumbnails and archive reads run on one worker thread; the UI thread only uploads textures and draws.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class CharacterInstance;

namespace abrowser {

enum class Game { None, RBO, GOF2, GOF1, MBAACC, MB, PB2K1, Generic, UNI2, MBTL, DFCI, UNIST, UNI, MBAC, REACT, QOH99, QOH98, ROSA, LILIAN, DMP };
const char *GameName(Game g);

struct GameInfo {
	Game game = Game::None;
	std::string root;                    // the folder the user picked
	std::string dataDir;                 // folder that holds the archives / loose character files
	std::vector<std::string> archives;   // UTF-8 paths, game priority order (later overrides earlier)
};
// Looks at file names only (no archive is opened). Game::None when the folder holds nothing recognisable.
GameInfo DetectGame(const std::string &dir);

extern bool show;                        // the dockable window (closed at startup unless Preferences > "Open the archive browser on startup")
// Dock node the window joins as a tab the first time it opens (MainFrame sets it to the Right Pane's node; 0 = float, sized by ui::FitNextWindow).
// Only used while imgui.ini has nothing for the window: a size / dock place the user picked is kept.
extern unsigned dockTarget;
// Shows the window; gamesPage = the game list (every supported game, install found or Locate..., recent folders / files) instead of the listing.
void ShowWindow(bool gamesPage = false);
// Opens a game folder, an archive or a loose file's folder in the browser (and shows the window). Returns an error text or empty.
std::string OpenPath(const std::string &path);
// File dialogs + OpenPath.
void OpenArchiveDialog();
void OpenGameFolderDialog(Game want = Game::None);   // Game::None = auto-detect
// The last browsed folder / archive (restored on the next start). Empty = none.
const std::string &LastBrowsed();
const std::vector<std::string> &RecentBrowsed();

// What the browser asks MainFrame to do with the entry the user opened.
struct OpenRequest {
	enum Kind { None, Han2Stem, Gof1Entry, LooseFile } kind = None;
	std::string stem;                                      // Han2Stem: character file name without extension
	std::function<bool(const std::string &, std::vector<uint8_t> &)> read;   // Han2Stem: reads the character's files from the mounted archives (priority order)
	std::string archivePath, entryName, origin;            // Gof1Entry / write-back target
	std::string path;                                      // LooseFile: a file on disk (loose, or a managed working copy of an archive entry)
};
// Draws the window; true when the user opened something (req filled). recentFiles: the editor's recent files (games page).
bool Draw(OpenRequest &req, const std::vector<std::string> &recentFiles);

// ---- writing back -----------------------------------------------------------------------------------------------------------------------------------
struct EntryEdit { std::string name; std::vector<uint8_t> data; };   // name as stored (CP932 for PAC / GOF1)
// Replaces / adds entries in an archive file in place: <archive>.bak is kept (the first time), the rebuilt archive is written next to it and swapped in.
// Any mounted copy of the archive in the browser is re-read. Works for PAC (RBO / GOF2), GOF1 .p and every fbarc kind.
bool ReplaceEntries(const std::string &archivePath, const std::vector<EntryEdit> &edits, std::string *err);

// Characters opened out of an archive: Save goes through these (all keep <archive>.bak the first time and re-read the mounted archive).
// Writes the edited character back into the archive it was opened from (PAC: .DT2 / .DAT and the changed GOF2 .PAT / .CHP; GOF1: the entry).
bool SaveCharacterIntoArchive(CharacterInstance &ch, const std::string &archivePath, std::string *err);
// A managed working copy of an archive entry (see OpenRequest::LooseFile) was saved: write its bytes back into the archive. *hadOrigin = false when the
// file is not a working copy (nothing to do).
bool SaveEntryBytesIntoArchive(const std::string &loosePath, std::string *err, bool *hadOrigin);
bool SwapRebuiltArchive(const std::string &archivePath, const std::string &rebuiltPath, std::string *err);

// Character diff (issue #131): finds the character file `fileName` (its .txt or .ha6 name, e.g. "ryougi_0.txt") in an archive (.p ...) or a game folder (the
// game's archives in its own search order, MBAACC 0008, 0003, 0005, 0002, 0007, 0000, 0004, 0006, 0001 with the first one that has it winning; a loose file
// only when no archive has it) and unpacks it with its stack into stageRoot (always rewritten).
// Returns the file to load (a loose file is returned in place); '' and *err when not found. *foundIn = the archive or file it came from.
// Loads one character file of any family the editor reads, by content (as File > Open routes it). *fmt = what it was recognised as.
bool LoadCharacterFile(CharacterInstance &ch, const std::string &path, std::string *fmt, std::string *err);
std::string StageCharacterByName(const std::string &archiveOrFolder, const std::string &fileName, const std::string &stageRoot, std::string *foundIn, std::string *err);
// Issue #139: the game's copy of a file a character .txt names but its folder lacks ('' = none). Registered with SetStackFileResolver (ini.h).
std::string ResolveStackFileFromGame(const std::string &iniPath, const std::string &fileName);
// ---- MBAACC game archives (archive_gamepack.cpp) --------------------------------------------------------------------------------------------------------
// MBAA.exe reads a file from the mounted .p archives first and only falls back to the loose file when no archive holds it, so "unpack" writes every
// file into the game folder and then moves 0000.p ... 0008.p into <game>\_packed_backup. dir "" = the MBAACC folder open in the browser / the found install.
void UnpackGameDialog(const std::string &dir = std::string());     // confirm (N files, folder, backup, undo) -> background job with progress
void RestorePackedDialog(const std::string &dir = std::string());  // moves the backed-up .p files back into the game folder
void PackArchivesDialog(const std::string &dir = std::string());   // rebuilds .p files with the changed loose files (keeps <name>.p.bak)
void DrawGamePackDialogs();                                         // every frame (called from Draw)
bool GamePackBusy();
std::string GamePackResult(bool *ok = nullptr);
bool HasPackedBackup(const std::string &dir);
bool HasGameArchives(const std::string &dir);
// Script commands without dialogs: unpackgame <dir> | restorepacked <dir> | packgame [+add] [+force] <dir|archive.p>. false = not one of them or failed (*msg).
bool GamePackScript(const std::string &cmd, const std::string &arg, std::string *msg);

// ---- scripted UI (tests / screenshots without the real mouse) ----------------------------------------------------------------------------------------
// Commands (MainFrame's --ui-script runner forwards them): browse <path> | source <substring> | filter <text> | type <name|all> | select <substring> | next | prev
//   | open | key <Up|Down|Enter|Home|End|PageDown|PageUp> | frame <n> | palette <n> | zoom <fit|1|2|4> | thumbs <on|off>
//   | browser <open|games|close> (show the window / show it on the game list / close it)
bool ScriptCommand(const std::string &cmd, const std::string &arg, std::string *msg);
// Start card (nothing open and the browser closed): a small centred panel with "Archive Browser (Ctrl+B)", "Game list" and "Open...".
// Returns a file the user picked to open ('' = none).
std::string DrawWelcome(const std::vector<std::string> &recentFiles);
bool Busy();          // loads / previews / thumbnails still running
// UI-thread terminal barrier: drain accepted jobs and join before UI/GL/static teardown.
void ShutdownWorkers();

} // namespace abrowser

#endif
