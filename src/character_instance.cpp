#include "han2_browser.h"
#include "app_log.h"
#include "character_instance.h"
#include "framedata_ha4.h"
#include <cstring>
#include "ini.h"
#include "misc.h"
#include "ha4_character.h"
#include "han2_character.h"
#include "framedata_han2.h"
#include "han2_pat.h"
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <windows.h>

CharacterInstance::CharacterInstance()
	: parts(&cg)
{
	// Undo tracks the whole pattern list; the baseline is captured lazily on
	// the first UI frame after (re)load.
	undoManager.attach(&frameData.m_sequences);
	// French-Bread parts are saved with the character (SyncPartsToContainer), so their edits are part of its history.
	partsUndo.enabled = [this] { return parts.fbPartModel && frameData.isHan2(); };
	partsUndo.onSheetsRestored = [this] { han2::UploadPartsTextures(parts); };
	undoManager.addChannel(&partsUndo);
	undoManager.addChannel(&notesUndo);
	state.pattern = 0;
	state.frame = 0;
	state.spriteId = -1;
	// FrameData::mark_modified() tells the undo manager which patterns changed (incremental commits).
	undoManager.setDirtyFeed(&frameData.undoDirtyFeed);
}

CharacterInstance::~CharacterInstance()
{
	MvScriptIndex::Unregister(&frameData);
}

void CharacterInstance::loadMvScripts(const std::string& txtPath)
{
	// MBTL moves spawn patterns from Squirrel scripts (chrXXX_mv_*.txt) next
	// to the character txt. Parse them so the spawn visualization can show
	// script-driven spawns; harmless no-op for games without such files.
	if (m_mvScripts.loadForCharacter(txtPath)) {
		m_mvScripts.resolveCodeNames(&frameData);
		MvScriptIndex::Register(&frameData, &m_mvScripts);
		HC_LOG_INFO("[MvScript] {}: {} script spawn(s) parsed from move scripts",
			   m_name.c_str(), (int)m_mvScripts.allSpawns().size());
	} else {
		MvScriptIndex::Unregister(&frameData);
	}
}

bool CharacterInstance::loadFromTxt(const std::string& txtPath)
{
	m_txtPath = txtPath;

	// Use existing LoadFromIni function, now with .pat support
	// LoadFromIni will load all files and set m_topHA6Path to File01 (character-specific)
	// for uni2/mbtl/dbfci/unist characters, or File00 for single-file characters
	const bool loaded = LoadFromIni(&frameData, &cg, txtPath, &m_topHA6Path, &parts, &m_patPath);
	m_stackFallbacks = LastStackFallbacks();
	stackFallbacksShown = false;
	if (!loaded) {
		return false;
	}

	// Extract character name from .txt filename
	std::filesystem::path p(txtPath);
	m_name = p.stem().string();

	// Extract HA6 paths from .txt file
	int fileNum = GetPrivateProfileIntA("DataFile", "FileNum", 0, txtPath.c_str());
	if (fileNum > 0) {
		std::string folder = txtPath.substr(0, txtPath.find_last_of("\\/"));
		m_ha6Paths.clear();

		for (int i = 0; i < fileNum; i++) {
			char ha6file[256]{};
			std::stringstream ss;
			ss << "File" << std::setfill('0') << std::setw(2) << i;
			GetPrivateProfileStringA("DataFile", ss.str().c_str(), nullptr, ha6file, 256, txtPath.c_str());

			std::string fullpath = folder + "\\" + ha6file;
			m_ha6Paths.push_back(fullpath);
		}
	}

	// Extract CG path
	char cgFile[256]{};
	GetPrivateProfileStringA("BmpcutFile", "File00", nullptr, cgFile, 256, txtPath.c_str());
	if (cgFile[0] != '\0') {
		std::string folder = txtPath.substr(0, txtPath.find_last_of("\\/"));
		m_cgPath = folder + "\\" + cgFile;
	}

	m_isModified = false;
	undoManager.reset();  // document replaced: new baseline, no history
	loadNotes();

	// Load MBTL move scripts for script-spawn visualization
	loadMvScripts(txtPath);

	// Auto-load effect character if effect.txt exists in same folder
	// (but don't try to load effect for the effect itself - prevents infinite loop)
	if (m_name != "effect") {
		loadEffectCharacter();
	}

	return true;
}

bool CharacterInstance::loadChrHA6FromTxt(const std::string& txtPath)
{
	m_txtPath = txtPath;

	// Use LoadChrHA6FromIni to load only File01 (character .ha6)
	const bool loaded = LoadChrHA6FromIni(&frameData, &cg, txtPath, &m_topHA6Path, &parts, &m_patPath);
	m_stackFallbacks = LastStackFallbacks();
	stackFallbacksShown = false;
	if (!loaded) {
		return false;
	}

	// Extract character name from .txt filename
	std::filesystem::path p(txtPath);
	m_name = p.stem().string();

	// Extract HA6 path (only File01)
	int fileNum = GetPrivateProfileIntA("DataFile", "FileNum", 0, txtPath.c_str());
	if (fileNum >= 2) {
		std::string folder = txtPath.substr(0, txtPath.find_last_of("\\/"));
		m_ha6Paths.clear();

		char ha6file[256]{};
		GetPrivateProfileStringA("DataFile", "File01", nullptr, ha6file, 256, txtPath.c_str());

		if (ha6file[0] != '\0') {
			std::string fullpath = folder + "\\" + ha6file;
			m_ha6Paths.push_back(fullpath);
		}
	}

	// Extract CG path
	char cgFile[256]{};
	GetPrivateProfileStringA("BmpcutFile", "File00", nullptr, cgFile, 256, txtPath.c_str());
	if (cgFile[0] != '\0') {
		std::string folder = txtPath.substr(0, txtPath.find_last_of("\\/"));
		m_cgPath = folder + "\\" + cgFile;
	}

	m_isModified = false;
	undoManager.reset();  // document replaced: new baseline, no history
	loadNotes();

	// Load MBTL move scripts for script-spawn visualization
	loadMvScripts(txtPath);

	return true;
}

bool CharacterInstance::loadHA6(const std::string& ha6Path, bool patch)
{
	if (!frameData.load(ha6Path.c_str(), patch)) {
		return false;
	}

	// Extract character name from filename
	std::filesystem::path p(ha6Path);
	m_name = p.stem().string();

	if (!patch) {
		m_ha6Paths.clear();
	}
	m_ha6Paths.push_back(ha6Path);
	m_topHA6Path = ha6Path;

	// MBAC Hantei4 .DAT: sprites, palette, parts and EFFECT.DAT come with it
	if (frameData.isHA4()) {
		ha4::AttachCharacterResources(*this, ha6Path);
	}

	m_isModified = false;
	undoManager.reset();  // document replaced: new baseline, no history
	loadNotes();
	return true;
}

bool CharacterInstance::loadHan2(const std::string& stem,
	const std::function<bool(const std::string&, std::vector<uint8_t>&)>& read,
	const std::string& origin, const std::string& saveTarget, std::string& err)
{
	std::string summary;
	if (!han2::LoadCharacter(*this, stem, read, origin, &summary, &err)) { han2ui::PushLoadReport(stem, "", {err}, true); return false; }
	{
		std::vector<std::string> w;
		if (summary.find("no .DAT") != std::string::npos && !(frameData.m_han2 && frameData.m_han2->sub == 2)) w.push_back("no .DAT next to the .DT2: no sprites / parts");   // GOF2 keeps parts and sprites in <stem>NN.PAT / .CHP
		if (summary.find("no CG") != std::string::npos) w.push_back("no CG sprite bank found");
		if (summary.find("parts: ") != std::string::npos) w.push_back("parts could not be converted: " + summary.substr(summary.find("parts: ") + 7));
		han2ui::PushLoadReport(stem, summary, w, false);
	}
	m_name = stem;
	m_ha6Paths.clear();
	m_topHA6Path = saveTarget;
	if (!saveTarget.empty()) m_ha6Paths.push_back(saveTarget);
	m_isModified = false;
	undoManager.reset();
	return true;
}

bool CharacterInstance::loadGof1File(const std::string& path, std::string& err)
{
	if (!han2::LoadGof1CharacterFile(*this, path, &err)) return false;
	m_name = std::filesystem::u8path(path).stem().string();
	m_ha6Paths.clear(); m_ha6Paths.push_back(path); m_topHA6Path = path;
	m_isModified = false; undoManager.reset();
	return true;
}

bool CharacterInstance::loadPb2k1File(const std::string& path, std::string& err)
{
	if (!han2::LoadPb2k1CharacterFile(*this, path, &err)) return false;
	m_name = std::filesystem::u8path(path).stem().string();
	m_ha6Paths.clear(); m_ha6Paths.push_back(path); m_topHA6Path = path;
	m_isModified = false; undoManager.reset();
	return true;
}

bool CharacterInstance::loadQohFile(const std::string& path, int version, std::string& err)
{
	if (!han2::LoadQohCharacterFile(*this, path, version, &err)) return false;
	m_name = std::filesystem::u8path(path).stem().string();
	m_ha6Paths.clear(); m_ha6Paths.push_back(path); m_topHA6Path = path;
	m_isModified = false; undoManager.reset();
	return true;
}

bool CharacterInstance::loadGof1(const std::string& archivePath, const std::string& entryName, std::string& err)
{
	if (!han2::LoadGof1Character(*this, archivePath, entryName, &err)) return false;
	std::string n = entryName; size_t dot = n.find_last_of('.'); if (dot != std::string::npos) n = n.substr(0, dot);
	m_name = n; m_ha6Paths.clear(); m_topHA6Path.clear();
	m_isModified = false; undoManager.reset();
	return true;
}

void CharacterInstance::loadNotes()
{
	if (m_topHA6Path.empty()) return;
	std::string error;
	if (!frameData.notes.loadForHa6(m_topHA6Path, frameData.m_sequences, &error))
		m_notesError = error;
	else
		m_notesError.clear();
}

bool CharacterInstance::saveNotes(const std::string& ha6Path, bool onlyIfChanged)
{
	// Only touch the side file when there is something to write: notes exist,
	// or the user removed the last one (dirty). A notes file that failed to
	// parse is never overwritten. The HA6 is already on disk when this runs, so
	// a failure here is reported as a warning (m_lastSaveWarning), never as a
	// failed save; the notes stay dirty and the next save retries them.
	if (!m_notesError.empty()) {
		m_lastSaveWarning = "Notes were not saved (the notes file could not be loaded): " + m_notesError;
		return false;
	}
	if (onlyIfChanged ? !frameData.notes.dirty : (frameData.notes.notes.empty() && !frameData.notes.dirty)) return true;
	const std::string notesPath = Ha6Notes::PathFor(ha6Path);
	if (!frameData.notes.save(notesPath)) {
		m_lastSaveWarning = "Notes were not saved: could not write " + notesPath;
		return false;
	}
	frameData.notes.markSaved();
	frameData.notes.legacyPayload.clear();   // backed up beside this save; later saves need not check it again
	frameData.notes.event("sidecar saved");
	return true;
}

bool CharacterInstance::loadCG(const std::string& cgPath)
{
	if (!cg.load(cgPath.c_str())) {
		return false;
	}

	m_cgPath = cgPath;

	// Update Parts CG reference if Parts is loaded
	if (parts.loaded) {
		parts.updateCGReference(&cg);
	}

	return true;
}

bool CharacterInstance::loadPAT(const std::string& patPath)
{
	if (!parts.Load(patPath.c_str())) {
		return false;
	}

	m_patPath = patPath;
	return true;
}

// MBAC .DAT: the CG blob is embedded; sprite edits made in the CG manager (any size: the container recomputes its offsets on save) go back into it.
static void SyncHa4Cg(CharacterInstance& ch)
{
	if (!ch.frameData.isHA4() || !ch.cg.m_loaded || ch.cg.foreign()) return;
	auto& blob = ch.frameData.m_ha4->cg;
	if (blob.empty()) return;
	if (blob.size() != ch.cg.bank_size() || memcmp(blob.data(), ch.cg.bank_data(), blob.size()) != 0)
		blob.assign((const uint8_t*)ch.cg.bank_data(), (const uint8_t*)ch.cg.bank_data() + ch.cg.bank_size());
}

bool CharacterInstance::save()
{
	m_lastSaveError.clear();
	m_lastSaveWarning.clear();
	if (m_topHA6Path.empty()) {
		return false;
	}

	// Commit any pending edit first: a stacked character's save filters on
	// Sequence::modified, which the undo commit keeps current.
	undoManager.flush();
	SyncHa4Cg(*this);
	if (frameData.isHan2()) {
		std::string perr;
		if (!han2::SyncPartsToContainer(*this, nullptr, &perr)) { m_lastSaveError = "parts: " + perr; return false; }
	}
	// Only mark clean if the file actually reached disk.
	if (!frameData.save(m_topHA6Path.c_str())) {
		return false;
	}
	if (frameData.isHan2()) { std::string perr; if (!han2::SaveCompanions(*this, m_topHA6Path, &perr)) { m_lastSaveError = perr; return false; } }
	m_isModified = false;
	undoManager.markClean();  // undoing back to this revision clears dirty
	saveNotes(m_topHA6Path);  // a failure only sets m_lastSaveWarning: the HA6 itself is saved
	return true;
}

bool CharacterInstance::saveAs(const std::string& ha6Path)
{
	m_lastSaveError.clear();
	m_lastSaveWarning.clear();
	undoManager.flush();
	SyncHa4Cg(*this);
	if (frameData.isHan2()) {
		std::string perr;
		if (!han2::SyncPartsToContainer(*this, nullptr, &perr)) { m_lastSaveError = "parts: " + perr; return false; }
	}
	if (!frameData.save(ha6Path.c_str())) {
		return false;
	}
	if (frameData.isHan2()) { std::string perr; if (!han2::SaveCompanions(*this, ha6Path, &perr)) { m_lastSaveError = perr; return false; } }
	frameData.notes.dirty = frameData.notes.dirty || !frameData.notes.notes.empty();
	saveNotes(ha6Path);  // a failure only sets m_lastSaveWarning: the HA6 itself is saved
	m_topHA6Path = ha6Path;

	// Update ha6 paths list
	m_ha6Paths.clear();
	m_ha6Paths.push_back(ha6Path);

	m_isModified = false;
	undoManager.markClean();  // undoing back to this revision clears dirty
	return true;
}

bool CharacterInstance::saveModifiedOnly(const std::string& ha6Path)
{
	m_lastSaveError.clear();
	m_lastSaveWarning.clear();
	undoManager.flush();
	if (!frameData.save_modified_only(ha6Path.c_str())) {
		return false;
	}
	saveNotes(ha6Path, true);  // only when the notes changed; a failure only sets m_lastSaveWarning

	// Add to .txt if we have one
	if (!m_txtPath.empty()) {
		std::filesystem::path p(ha6Path);
		AddHA6ToTxt(m_txtPath, p.filename().string());
		m_ha6Paths.push_back(ha6Path);
		m_topHA6Path = ha6Path;
	}

	m_isModified = false;
	undoManager.markClean();  // undoing back to this revision clears dirty
	return true;
}

bool CharacterInstance::savePAT()
{
	if (m_patPath.empty()) {
		return false;
	}
	return savePATAs(m_patPath);
}

bool CharacterInstance::savePATAs(const std::string& patPath)
{
	if (m_patDocument) undoManager.flush();   // the pending edit belongs to the revision being saved
	if (!parts.Save(patPath.c_str()))
		return false;
	m_patPath = patPath;
	if (m_patDocument) {
		parts.filePath = patPath;
		m_isModified = false;
		undoManager.markClean();   // undoing back to this revision clears the '*'
	}
	return true;
}

void CharacterInstance::makePatDocument()
{
	if (m_patDocument) return;
	m_patDocument = true;
	// The one-frame placeholder pattern is not document data: diff an empty list instead, so only the parts channel
	// records steps.
	undoManager.attach(&m_patUndoDoc);
	m_patDocUndo = std::make_unique<PartsUndoChannel>(&parts);
	undoManager.addChannel(m_patDocUndo.get());
	undoManager.reset();
}

std::unique_ptr<CharacterInstance> MakePatPlaceholderCharacter(const std::string& name)
{
	auto character = std::make_unique<CharacterInstance>();
	character->frameData.initEmpty();
	character->setName(name);
	if (auto seq = character->frameData.get_sequence(0)) {
		auto frame = &seq->frames.emplace_back();
		if (frame->AF.layers.empty()) frame->AF.layers.push_back({});
		frame->AF.layers[0].usePat = true;
		frame->AF.layers[0].spriteId = 0;   // the first part set
	}
	return character;
}

void CharacterInstance::newPatDocument(bool mbaaccFormat)
{
	parts.initEmpty();
	parts.useMBAACCFormat = mbaaccFormat;
	if (mbaaccFormat) parts.shapes.clear();   // MBAACC .pat files have no VEST block (every part is a plane)
	parts.filePath.clear();
	m_patPath.clear();
	makePatDocument();
	undoManager.reset();
}

void CharacterInstance::setName(const std::string& name)
{
	m_name = name;
}

std::string CharacterInstance::getName() const
{
	return m_name;
}

std::string CharacterInstance::getDisplayName() const
{
	if (m_name.empty()) {
		return m_isModified ? "Untitled*" : "Untitled";
	}
	return m_isModified ? m_name + "*" : m_name;
}

void CharacterInstance::markModified()
{
	m_isModified = true;
}

void CharacterInstance::clearModified()
{
	m_isModified = false;
}

bool CharacterInstance::isModified() const
{
	return m_isModified;
}

const std::vector<std::string>& CharacterInstance::getHA6Paths() const
{
	return m_ha6Paths;
}

const std::string& CharacterInstance::getCGPath() const
{
	return m_cgPath;
}

const std::string& CharacterInstance::getPATPath() const
{
	return m_patPath;
}

const std::string& CharacterInstance::getTxtPath() const
{
	return m_txtPath;
}

const std::string& CharacterInstance::getTopHA6Path() const
{
	return m_topHA6Path;
}

std::string CharacterInstance::getBaseFolder() const
{
	// Get the folder containing the .txt or .ha6 file
	std::string basePath;
	if (!m_txtPath.empty()) {
		basePath = m_txtPath;
	} else if (!m_topHA6Path.empty()) {
		basePath = m_topHA6Path;
	} else {
		return "";
	}

	size_t lastSlash = basePath.find_last_of("\\/");
	std::string folder;
	if (lastSlash != std::string::npos) {
		folder = basePath.substr(0, lastSlash);
	} else {
		folder = "";
	}
	
	// Normalize path for consistency
	return normalizePath(folder);
}

bool CharacterInstance::isInMBAACCDataFolder() const
{
	std::string baseFolder = getBaseFolder();
	if (baseFolder.empty()) {
		return false;
	}

	// Check if path ends with /data or contains /data/
	size_t dataPos = baseFolder.find("/data");
	if (dataPos == std::string::npos) {
		dataPos = baseFolder.find("\\data");
	}

	if (dataPos == std::string::npos) {
		return false;
	}

	// Check if effect.txt exists in the same folder (baseFolder is already normalized)
	std::string effectTxtPath = baseFolder + "/effect.txt";
	std::filesystem::path effectPath(effectTxtPath);
	return std::filesystem::exists(effectPath);
}

CharacterInstance* CharacterInstance::getEffectCharacter() const
{
	return effectCharacter.get();
}

bool CharacterInstance::loadEffectCharacter()
{
	// Get this character's folder
	std::string baseFolder = getBaseFolder();
	if (baseFolder.empty()) {
		return false;
	}

	// Try character's folder first (MBAACC: data/chr###/effect.txt)
	// baseFolder is already normalized, so use forward slashes consistently
	std::string effectTxtPath = baseFolder + "/effect.txt";
	std::filesystem::path effectPath(effectTxtPath);

	bool useParentDirectory = false;
	std::string effectFolder = baseFolder;

	// If not found in character folder, try parent directory (UNI: data/effect.txt)
	if (!std::filesystem::exists(effectPath)) {
		std::filesystem::path charPath(baseFolder);
		std::filesystem::path parentPath = charPath.parent_path();
		effectFolder = normalizePath(parentPath.string());  // Normalize after filesystem operation

		effectTxtPath = effectFolder + "/effect.txt";
		effectPath = effectTxtPath;

		if (!std::filesystem::exists(effectPath)) {
			return false;  // No effect.txt found in character or parent folder
		}

		useParentDirectory = true;
		HC_LOG_INFO("[Effect] {}: Using shared effect.txt from parent directory", m_name.c_str());
	}

	// Create and load effect character
	auto effect = std::make_unique<CharacterInstance>();
	if (!effect->loadFromTxt(effectTxtPath)) {
		HC_LOG_ERROR("[Effect] Failed to load effect.txt from: {}", effectFolder.c_str());
		return false;
	}

	effect->setName("effect");

	// Try loading PAT file
	// UNI uses sys_effect.pat in parent directory, MBAACC uses effect.pat in character folder
	std::string effectPatPath;
	if (useParentDirectory) {
		// UNI: data/sys_effect.pat
		effectPatPath = effectFolder + "/sys_effect.pat";
		std::filesystem::path patPath(effectPatPath);

		if (std::filesystem::exists(patPath)) {
			bool patLoaded = effect->loadPAT(effectPatPath);
			HC_LOG_INFO("[Effect] {}: sys_effect.pat {} from parent directory ({} part sets)",
				   m_name.c_str(),
				   patLoaded ? "loaded" : "FAILED",
				   patLoaded ? (int)effect->parts.partSets.size() : 0);
		} else {
			HC_LOG_WARN("[Effect] {}: sys_effect.pat not found in parent directory", m_name.c_str());
		}
	} else {
		// MBAACC: data/chr###/effect.pat
		effectPatPath = effectFolder + "/effect.pat";
		std::filesystem::path patPath(effectPatPath);

		if (std::filesystem::exists(patPath)) {
			bool patLoaded = effect->loadPAT(effectPatPath);
			HC_LOG_INFO("[Effect] {}: effect.pat {} ({} part sets)",
				   m_name.c_str(),
				   patLoaded ? "loaded" : "FAILED",
				   patLoaded ? (int)effect->parts.partSets.size() : 0);
		}
	}

	effectCharacter = std::move(effect);
	HC_LOG_INFO("[Effect] {}: Loaded effect character from {}", m_name.c_str(), effectFolder.c_str());
	return true;
}
