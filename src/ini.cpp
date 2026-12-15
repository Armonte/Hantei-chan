#include "ini.h"
#include "tlog.h"
#include "parts/parts.h"
#include "misc.h"
#include "extension_profile.h"
#include "update_notice.h"
#include "app_log.h"
#include "stage3d/s3d_blender.h"
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include <cctype>
#include <filesystem>
#include <windows.h>

#include <imgui.h>
#include <imgui_internal.h>

Settings gSettings;

static void* ReadOpen(ImGuiContext*, ImGuiSettingsHandler*, const char* name)
{
	return &gSettings;
}

static void ReadLine(ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line)
{
	float x, y, z;
	int i;
	float j;
	if (sscanf(line, "Color=%f,%f,%f", &x, &y, &z) == 3) {
		gSettings.color[0] = x;
		gSettings.color[1] = y;
		gSettings.color[2] = z;
	} else if (sscanf(line, "Zoom=%f", &j) == 1) {
		gSettings.zoomLevel = j;
	} else if (sscanf(line, "Bilinear=%i", &i) == 1){
		gSettings.bilinear = i; 
	} else if (sscanf(line, "Theme=%i", &i) == 1){
		gSettings.theme = i;
	} else if (sscanf(line, "ShowConsole=%i", &i) == 1){
		gSettings.showConsole = i != 0;
	} else if (sscanf(line, "AbsoluteScrubDefault=%i", &i) == 1){
		gSettings.absoluteScrubDefault = i != 0;
	} else if (sscanf(line, "JlFrameStep=%i", &i) == 1){
		gSettings.jlFrameStep = i != 0;
	} else if (sscanf(line, "PageKeysStepStates=%i", &i) == 1){
		gSettings.pageKeysStepStates = i != 0;
	} else if (sscanf(line, "BoxFillsAdditive=%i", &i) == 1){
		gSettings.boxFillsAdditive = i != 0;
	} else if (sscanf(line, "InlinePatternList=%i", &i) == 1){
		gSettings.inlinePatternList = i != 0;
	} else if (sscanf(line, "PatternListWindow=%i", &i) == 1){
		gSettings.patternListWindow = i != 0;
	} else if (sscanf(line, "TimelineDurationLane=%i", &i) == 1){
		gSettings.timelineDurationLane = i != 0;
	} else if (sscanf(line, "ShowPatternList=%i", &i) == 1){
		gSettings.showPatternList = i != 0;
	} else if (sscanf(line, "ScrubHoldDelayMs=%i", &i) == 1){
		gSettings.scrubHoldDelayMs=std::clamp(i,0,2000);
	} else if (sscanf(line, "ScrubRepeatMs=%i", &i) == 1){
		gSettings.scrubRepeatMs=std::clamp(i,1,1000);
	} else if (sscanf(line, "CompactUi=%i", &i) == 1){
		gSettings.compactUi = i != 0;
	} else if (sscanf(line, "HideEmptyPatterns=%i", &i) == 1){
		gSettings.hideEmptyPatterns = i != 0;
	} else if (sscanf(line, "HideFramelessPatterns=%i", &i) == 1){
		gSettings.hideFramelessPatterns = i != 0;
	} else if (sscanf(line, "FontSize=%f", &x) == 1){
		gSettings.fontSize = x;
	} else if (sscanf(line, "posX=%i", &i) == 1){
		gSettings.posX = i;
	} else if (sscanf(line, "posY=%i", &i) == 1){
		gSettings.posY = i;
	} else if (sscanf(line, "sizeX=%i", &i) == 1){
		gSettings.winSizeX = i;
	} else if (sscanf(line, "sizeY=%i", &i) == 1){
		gSettings.winSizeY = i;
	} else if (sscanf(line, "Maximized=%i", &i) == 1){
		gSettings.maximized = i;
	} else if (sscanf(line, "DetachableWindows=%i", &i) == 1){
		gSettings.detachableWindows = i != 0;
	} else if (sscanf(line, "InvertWheelZoom=%i", &i) == 1){
		gSettings.invertWheelZoom = i != 0;
	} else if (sscanf(line, "StagePatAuthoring=%i", &i) == 1){
		gSettings.stagePatAuthoring = i != 0;
	} else if (sscanf(line, "OpenBrowserOnStartup=%i", &i) == 1){
		gSettings.openBrowserOnStartup = i != 0;
	} else if (sscanf(line, "MbtlCgZoomFilter=%i", &i) == 1){
		gSettings.mbtlCgZoomFilter = i != 0;
	} else if (sscanf(line, "StageClampCamera=%i", &i) == 1){
		gSettings.stageClampCamera = i != 0;
	} else if (sscanf(line, "StageGame=%i", &i) == 1){
		gSettings.stageGame = i;
	} else if (sscanf(line, "BackupHa6=%i", &i) == 1){
		gSettings.backupHa6 = i != 0;
	} else if (sscanf(line, "BackupPat=%i", &i) == 1){
		gSettings.backupPat = i != 0;
	} else if (sscanf(line, "BackupKeep=%i", &i) == 1){
		gSettings.backupKeep = i < 0 ? 0 : i;
	} else if (strncmp(line, "BackupFolder=", 13) == 0){
		gSettings.backupFolder = line + 13;
	} else if (strncmp(line, "Panels=", 7) == 0){
		// Panels=anim,attack,box,partset,part,shape,texture,tool (0/1)
		int v[8]{1, 1, 1, 1, 1, 1, 1, 1};
		sscanf(line + 7, "%d,%d,%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
		bool* dst[8] = {&gSettings.showAnimPane, &gSettings.showAttackPane, &gSettings.showBoxPane, &gSettings.showPatPartSetPane,
		                &gSettings.showPatPartPane, &gSettings.showPatShapePane, &gSettings.showPatTexturePane, &gSettings.showPatToolPane};
		for (int k = 0; k < 8; k++) *dst[k] = v[k] != 0;
	} else if (sscanf(line, "PatHighlight=%i,%f", &i, &j) == 2){
		gSettings.patHighlight = i != 0;
		gSettings.patHighlightOpacity = j;
	} else if (sscanf(line, "PatOutlineSelected=%i", &i) == 1){
		gSettings.patOutlineSelected = i != 0;
	} else if (strncmp(line, "PatColor", 8) == 0){
		// PatColorUv= / PatColorCenter= / PatColorSelected=r,g,b,a
		float c[4];
		float* dst = !strncmp(line, "PatColorUv=", 11) ? gSettings.patUvRectColor
			: !strncmp(line, "PatColorCenter=", 15) ? gSettings.patCenterColor
			: !strncmp(line, "PatColorSelected=", 17) ? gSettings.patSelectedColor : nullptr;
		const char* eq = strchr(line, '=');
		if (dst && eq && sscanf(eq + 1, "%f,%f,%f,%f", &c[0], &c[1], &c[2], &c[3]) == 4)
			for (int k = 0; k < 4; k++) dst[k] = c[k];
	} else if (strncmp(line, "MouseButtons=", 13) == 0){
		// pan button, draw button (0 left, 1 right, 2 middle); they must differ
		int pan = 0, draw = 1;
		if (sscanf(line + 13, "%d,%d", &pan, &draw) == 2 && pan >= 0 && pan <= 2 && draw >= 0 && draw <= 2 && pan != draw) {
			gSettings.mousePanButton = pan;
			gSettings.mouseDrawButton = draw;
		}
	} else if (sscanf(line, "SqHotReloadMode=%i", &i) == 1){
		gSettings.sqHotReloadMode = i == 1 ? 1 : 0;
	} else if (sscanf(line, "SqHotReload=%i", &i) == 1){
		gSettings.sqHotReload = i != 0;
	} else if (sscanf(line, "ImSaveUni2=%i", &i) == 1){
		gSettings.imSaveUni2 = i != 0;
	} else if (sscanf(line, "ImSaveMbtl=%i", &i) == 1){
		gSettings.imSaveMbtl = i != 0;
	} else if (strncmp(line, "SqGameDirUni2=", 14) == 0){
		gSettings.sqGameDirUni2 = line + 14;
	} else if (strncmp(line, "SqGameDirMbtl=", 14) == 0){
		gSettings.sqGameDirMbtl = line + 14;
	} else if (strncmp(line, "FpanimBundleDir=", 16) == 0){
		gSettings.fpanimBundleDir = line + 16;
	} else if (strncmp(line, "Stage3dBlenderPath=", 19) == 0){
		if (!s3d::BlenderPathIsPre5(line + 19)) gSettings.blenderPath = line + 19;
		else HC_LOG_WARN("ini: Stage3dBlenderPath {} is older than Blender 5 (the add-on needs 5.2): using {}", line + 19, gSettings.blenderPath);
		gSettings.blenderPathFromNewKey = true;
	} else if (strncmp(line, "BlenderPath=", 12) == 0){
		// pre-Preferences key (feat/blender-link): read once, the next save writes Stage3dBlenderPath= only
		if (!gSettings.blenderPathFromNewKey && !s3d::BlenderPathIsPre5(line + 12)) gSettings.blenderPath = line + 12;
	} else if (strncmp(line, "StageGameDir=", 13) == 0){
		gSettings.stageGameDir = line + 13;
	} else if (strncmp(line, "DiffSource=", 11) == 0){
		gSettings.diffSource = line + 11;
	} else if (sscanf(line,"GrabPoolInitialized=%i",&i)==1) {
  gSettings.grabPoolInitialized=i!=0;
 } else if (strncmp(line,"GrabPoolPath=",13)==0) {
  std::string path=line+13;
  if(!path.empty() && std::find(gSettings.grabCyclePool.begin(),gSettings.grabCyclePool.end(),path)==gSettings.grabCyclePool.end()) gSettings.grabCyclePool.push_back(path);
 } else if (strncmp(line, "Key=", 4) == 0){
		gSettings.keyBindings.push_back(line);
	} else if (strncmp(line, "RecentProject=", 14) == 0){
		// Normalize path when loading from INI for consistency
		std::string path = normalizePath(line + 14);
		if (!path.empty()) {
			gSettings.recentProjects.push_back(path);
		}
	} else if (strncmp(line, "RecentFile=", 11) == 0){
		std::string path = normalizePath(line + 11);
		if (!path.empty()) gSettings.recentFiles.push_back(path);
	}
}

static void Write(ImGuiContext* ctx, ImGuiSettingsHandler* handler, ImGuiTextBuffer* buf)
{
	buf->appendf("[%s][]\n", handler->TypeName);
	buf->appendf("Color=%f,%f,%f\n", gSettings.color[0], gSettings.color[1], gSettings.color[2]);
	buf->appendf("Zoom=%f\n", gSettings.zoomLevel);
	buf->appendf("Bilinear=%i\n", gSettings.bilinear);
	buf->appendf("Theme=%i\n", gSettings.theme);
	// Keys added after 0.1.2 are written only when they differ from their defaults, so an untouched
	// ini keeps the 0.1.2 contents.
	const Settings defaults{};
	if (gSettings.showPatternList != defaults.showPatternList) buf->appendf("ShowPatternList=%i\n", gSettings.showPatternList ? 1 : 0);
	if (gSettings.scrubHoldDelayMs != defaults.scrubHoldDelayMs) buf->appendf("ScrubHoldDelayMs=%i\n", gSettings.scrubHoldDelayMs);
	if (gSettings.scrubRepeatMs != defaults.scrubRepeatMs) buf->appendf("ScrubRepeatMs=%i\n", gSettings.scrubRepeatMs);
	if (applog::ConsoleShown()) buf->appendf("ShowConsole=1\n");   // closing the window itself turns it off too
	if (gSettings.absoluteScrubDefault) buf->appendf("AbsoluteScrubDefault=1\n");
	if (gSettings.jlFrameStep) buf->appendf("JlFrameStep=1\n");
	if (gSettings.pageKeysStepStates) buf->appendf("PageKeysStepStates=1\n");
	if (gSettings.boxFillsAdditive) buf->appendf("BoxFillsAdditive=1\n");
	if (!gSettings.inlinePatternList) buf->appendf("InlinePatternList=0\n");
	if (gSettings.patternListWindow) buf->appendf("PatternListWindow=1\n");
	if (gSettings.timelineDurationLane) buf->appendf("TimelineDurationLane=1\n");
	if (gSettings.compactUi != defaults.compactUi) buf->appendf("CompactUi=%i\n", gSettings.compactUi ? 1 : 0);
	if (gSettings.hideEmptyPatterns) buf->appendf("HideEmptyPatterns=1\n");
	if (gSettings.hideFramelessPatterns) buf->appendf("HideFramelessPatterns=1\n");
	buf->appendf("FontSize=%f\n", gSettings.fontSize);
	buf->appendf("posX=%hi\n", gSettings.posX);
	buf->appendf("posY=%hi\n", gSettings.posY);
	buf->appendf("sizeX=%hi\n", gSettings.winSizeX);
	buf->appendf("sizeY=%hi\n", gSettings.winSizeY);
	buf->appendf("Maximized=%i\n", gSettings.maximized);
	buf->appendf("DetachableWindows=%i\n", gSettings.detachableWindows ? 1 : 0);

	buf->appendf("InvertWheelZoom=%i\n", gSettings.invertWheelZoom ? 1 : 0);
	if (!gSettings.stageGameDir.empty()) buf->appendf("StageGameDir=%s\n", gSettings.stageGameDir.c_str());
	if (!gSettings.diffSource.empty()) buf->appendf("DiffSource=%s\n", gSettings.diffSource.c_str());
	buf->appendf("StageGame=%i\n", gSettings.stageGame);
	buf->appendf("StagePatAuthoring=%i\n", gSettings.stagePatAuthoring ? 1 : 0);
	buf->appendf("StageClampCamera=%i\n", gSettings.stageClampCamera ? 1 : 0);
	buf->appendf("MbtlCgZoomFilter=%i\n", gSettings.mbtlCgZoomFilter ? 1 : 0);
	buf->appendf("OpenBrowserOnStartup=%i\n", gSettings.openBrowserOnStartup ? 1 : 0);
	buf->appendf("BackupHa6=%i\n", gSettings.backupHa6 ? 1 : 0);
	buf->appendf("BackupPat=%i\n", gSettings.backupPat ? 1 : 0);
	buf->appendf("BackupKeep=%i\n", gSettings.backupKeep);
	if (!gSettings.backupFolder.empty()) buf->appendf("BackupFolder=%s\n", gSettings.backupFolder.c_str());
	buf->appendf("Panels=%d,%d,%d,%d,%d,%d,%d,%d\n", gSettings.showAnimPane, gSettings.showAttackPane, gSettings.showBoxPane,
		gSettings.showPatPartSetPane, gSettings.showPatPartPane, gSettings.showPatShapePane, gSettings.showPatTexturePane, gSettings.showPatToolPane);
	buf->appendf("PatHighlight=%i,%f\n", gSettings.patHighlight ? 1 : 0, gSettings.patHighlightOpacity);
	buf->appendf("PatOutlineSelected=%i\n", gSettings.patOutlineSelected ? 1 : 0);
	const float* uv = gSettings.patUvRectColor; const float* ce = gSettings.patCenterColor; const float* se = gSettings.patSelectedColor;
	buf->appendf("PatColorUv=%f,%f,%f,%f\n", uv[0], uv[1], uv[2], uv[3]);
	buf->appendf("PatColorCenter=%f,%f,%f,%f\n", ce[0], ce[1], ce[2], ce[3]);
	buf->appendf("PatColorSelected=%f,%f,%f,%f\n", se[0], se[1], se[2], se[3]);
	buf->appendf("MouseButtons=%i,%i\n", gSettings.mousePanButton, gSettings.mouseDrawButton);
	buf->appendf("SqHotReload=%i\n", gSettings.sqHotReload ? 1 : 0);
	buf->appendf("SqHotReloadMode=%i\n", gSettings.sqHotReloadMode);
	buf->appendf("ImSaveUni2=%i\n", gSettings.imSaveUni2 ? 1 : 0);
	buf->appendf("ImSaveMbtl=%i\n", gSettings.imSaveMbtl ? 1 : 0);
	if (!gSettings.sqGameDirUni2.empty()) buf->appendf("SqGameDirUni2=%s\n", gSettings.sqGameDirUni2.c_str());
	if (!gSettings.sqGameDirMbtl.empty()) buf->appendf("SqGameDirMbtl=%s\n", gSettings.sqGameDirMbtl.c_str());
	if (!gSettings.fpanimBundleDir.empty()) buf->appendf("FpanimBundleDir=%s\n", gSettings.fpanimBundleDir.c_str());
	if (!gSettings.blenderPath.empty()) buf->appendf("Stage3dBlenderPath=%s\n", gSettings.blenderPath.c_str());
	if (gSettings.grabPoolInitialized) buf->appendf("GrabPoolInitialized=1\n");
	for (const auto& path : gSettings.grabCyclePool) buf->appendf("GrabPoolPath=%s\n", path.c_str());
	for (const auto& k : gSettings.keyBindings)
		buf->appendf("%s\n", k.c_str());

	// Write recent projects (max 10)
	size_t maxRecent = gSettings.recentProjects.size() > 10 ? 10 : gSettings.recentProjects.size();
	for (size_t i = 0; i < maxRecent; i++) {
		buf->appendf("RecentProject=%s\n", gSettings.recentProjects[i].c_str());
	}

	size_t maxFiles = gSettings.recentFiles.size() > 10 ? 10 : gSettings.recentFiles.size();
	for (size_t i = 0; i < maxFiles; i++) {
		buf->appendf("RecentFile=%s\n", gSettings.recentFiles[i].c_str());
	}

	buf->append("\n");
}

void InitIni()
{
	ImGuiContext &context = *ImGui::GetCurrentContext();
	ImGuiSettingsHandler ini_handler{};
	ini_handler.TypeName = "Other settings";
	ini_handler.TypeHash = ImHashStr("Other settings");
	ini_handler.ReadOpenFn = ReadOpen;
	ini_handler.ReadLineFn = ReadLine;
	ini_handler.WriteAllFn = Write;
	context.SettingsHandlers.push_back(ini_handler);
	RegisterExtensionProfileSettings(context);
	updnotice::RegisterSettings(context);
	ImGui::LoadIniSettingsFromDisk(context.IO.IniFilename);
}


// [DataFile] file list of a project .txt, read the way the games do
// (Han6_ParseProjectTxt: uni2.exe 0x4C3BA0 / MBTL.exe 0x4A5A50): FileNum N and
// File%0*d with width 2, or 3 once N >= 100; without FileNum, a single
// [DataFile] File= entry.
namespace {
StackFileResolver& Resolver() { static StackFileResolver r; return r; }
thread_local std::vector<std::string> t_stackFallbacks;
}

void SetStackFileResolver(StackFileResolver resolver) { Resolver() = std::move(resolver); }
const std::vector<std::string>& LastStackFallbacks() { return t_stackFallbacks; }

// <folder>\<name>, or the resolver's copy when that file is missing (issue #139).
static std::string StackFilePath(const std::string& folder, const std::string& iniPath, const std::string& name)
{
	std::string full = folder + "\\" + name;
	if(name.empty() || !Resolver())
		return full;
	std::error_code ec;
	if(std::filesystem::exists(std::filesystem::u8path(full), ec))
		return full;
	std::string alt = Resolver()(iniPath, name);
	if(alt.empty())
		return full;
	HC_LOG_INFO("{}: {} is not in the character folder, loaded the game's copy {}", iniPath, name, alt);
	t_stackFallbacks.push_back(name + " -> " + alt);
	return alt;
}

static std::vector<std::string> ReadDataFileList(const std::string& iniPath)
{
	std::vector<std::string> names;
	int fileNum = GetPrivateProfileIntA("DataFile", "FileNum", 0, iniPath.c_str());
	if(fileNum > 0 && fileNum < 1000)
	{
		const int width = fileNum >= 100 ? 3 : 2;
		for(int i = 0; i < fileNum; i++)
		{
			char ha6file[256]{};
			std::stringstream ss;
			ss << "File" << std::setfill('0') << std::setw(width) << i;
			GetPrivateProfileStringA("DataFile", ss.str().c_str(), nullptr, ha6file, 256, iniPath.c_str());
			names.push_back(ha6file);
		}
	}
	else if(fileNum == 0)
	{
		char ha6file[256]{};
		GetPrivateProfileStringA("DataFile", "File", nullptr, ha6file, 256, iniPath.c_str());
		if(ha6file[0])
			names.push_back(ha6file);
	}
	return names;
}

static void LoadCgAndPat(CG *cg, const std::string& folder, const std::string& iniPath, Parts* parts, std::string* outPATPath)
{
	int cgNum = GetPrivateProfileIntA("BmpcutFile", "FileNum", 0, iniPath.c_str());
	std::string stem, ownStem;   // palette set loaded / the character folder's own (differ when the palettes came from the game)
	if(cgNum >= 1 && cg)
	{
		char cgFile[256]{};
		GetPrivateProfileStringA("BmpcutFile", "File00", nullptr, cgFile, 256, iniPath.c_str());

		std::string fullpath = StackFilePath(folder, iniPath, cgFile);
		// Palettes: the character folder's own <cg>.pal set when it has one, else the set beside the CG (the game's, when the CG
		// came from the game).
		ownStem = folder + "\\" + cgFile;
		ownStem = ownStem.substr(0, ownStem.find_last_of("."));
		stem = ownStem;
		std::error_code ec;
		if(!std::filesystem::exists(std::filesystem::u8path(ownStem + ".pal"), ec) && Resolver())
		{
			// The game's palettes sit beside its CG (the resolver staged the whole stack): take them from there.
			const std::string pal = StackFilePath(folder, iniPath, std::string(cgFile).substr(0, std::string(cgFile).find_last_of(".")) + ".pal");
			if(pal != ownStem + ".pal")
				stem = pal.substr(0, pal.size() - 4);
		}
		{ tlog::Scope _t("cg.load"); cg->load(fullpath.c_str()); }
		// <cg>.pal is PUPS palette file 0; <cg>_p1.._p7.pal are files 1..7
		// (CharaPalette_LoadPalAndPupsVariants, MBTL.exe 0x5934B0). A pattern's
		// PUPS value picks the file (issue #76).
		{ tlog::Scope _t("cg.pups"); cg->loadPupsPalettes(stem); }
	}

	// Load .pat file if available (for UNIST/DFCI/MBTL/UNI2 characters)
	int patNum = GetPrivateProfileIntA("PAniFile", "FileNum", 0, iniPath.c_str());
	if(patNum >= 1 && parts != nullptr)
	{
		char patFile[256]{};
		GetPrivateProfileStringA("PAniFile", "File00", nullptr, patFile, 256, iniPath.c_str());

		if(patFile[0] != '\0')
		{
			std::string fullpath = StackFilePath(folder, iniPath, patFile);
			bool _ok; { tlog::Scope _t("parts.load"); _ok = parts->Load(fullpath.c_str()); }
			if(_ok)
			{
				// The save path is the character folder's file, also when the parts came from the game's copy.
				if(outPATPath)
					*outPATPath = folder + "\\" + patFile;
			}
		}
	}

	// Palette edits save into the character folder, not over the game's copy. After the PAT: Parts::Load also loads the .pal
	// beside the .pat (the game's copy when the PAT came from the game).
	if(cg && stem != ownStem)
		for(int bank = 0; bank < 8; bank++)   // CG::kPupsBanks
		{
			const std::string p = cg->palettePath(bank);
			if(p.size() > stem.size() && p.compare(0, stem.size(), stem) == 0)
				cg->setPalettePath(bank, ownStem + p.substr(stem.size()));
		}
}

bool LoadFromIni(FrameData *framedata, CG *cg, const std::string& iniPath, std::string* outTopHA6Path, Parts* parts, std::string* outPATPath)
{
	t_stackFallbacks.clear();
	std::vector<std::string> ha6Names = ReadDataFileList(iniPath);
	if(ha6Names.empty())
		return false;
	const int fileNum = (int)ha6Names.size();
	std::string folder = iniPath.substr(0, iniPath.find_last_of("\\/"));

	// Save target (issue #46): the file whose patterns win in the game.
	// The games load File(N-1) first and File00 last, and a pattern already
	// loaded is kept (Han6_LoadProjectDataFiles_Reverse + Han6_LoadPattern_PSTR),
	// so the highest-indexed file wins -- except shared data outside the
	// project folder (../BaseData.HA6), whose PFLG template patterns only lend
	// timing to the character's own. So the target is the highest-indexed
	// file that is not shared data:
	//   UNI2/MBTL base   _temp, chrNNN, ../BaseData          -> chrNNN.ha6
	//   MBTL variant     _temp, chrNNN, chrNNN_7, ../BaseData -> chrNNN_7.ha6
	//   effect.txt       effect_temp, effect                  -> effect.ha6
	//   MBAACC           base, base_r, moon, moon_r           -> last file
	const int target = FrameData::StackSaveTarget(ha6Names);
	std::string topHA6File;
	if(target >= 0 && !ha6Names[target].empty())
		topHA6File = folder + "\\" + ha6Names[target];

	// Load in order; later files overlay earlier ones, which gives the game's
	// "highest index wins" for every pattern with frames. Files after the
	// target (shared BaseData) only fill empty slots: its patterns are
	// templates for slots the character also defines.
	for(int i = 0; i < fileNum; i++)
	{
		// The save target stays <folder>\\<name> (topHA6File) even when its bytes come from the game: saving writes the
		// character folder's own file.
		std::string fullpath = StackFilePath(folder, iniPath, ha6Names[i]);
		const bool fallback = i > target;
		bool _fl; { tlog::Scope _t("framedata.load"); _fl = framedata->load(fullpath.c_str(), i > 0, fallback); }
		if(!_fl)
			return false;
	}

	// With several files, saving writes only the target's own patterns
	// (plus edits), not the whole merged stack (issue #71).
	if(fileNum > 1)
		framedata->setOwnFile(target);

	if(outTopHA6Path && !topHA6File.empty())
		*outTopHA6Path = topHA6File;

	LoadCgAndPat(cg, folder, iniPath, parts, outPATPath);
	return true;
}

bool LoadStackLight(FrameData *framedata, CG *cg, const std::string& iniPath, const std::function<bool(const std::string &, std::vector<uint8_t> &)> &readCg)
{
	std::vector<std::string> ha6Names = ReadDataFileList(iniPath);
	if(ha6Names.empty())
		return false;
	const int fileNum = (int)ha6Names.size();
	const std::string folder = iniPath.substr(0, iniPath.find_last_of("\\/"));
	const int target = FrameData::StackSaveTarget(ha6Names);
	for(int i = 0; i < fileNum; i++)
	{
		bool ok; { tlog::Scope _t("framedata.load"); ok = framedata->load((folder + "\\" + ha6Names[i]).c_str(), i > 0, i > target); }
		if(!ok)
			return false;
	}
	if(fileNum > 1)
		framedata->setOwnFile(target);
	char cgFile[256]{};
	GetPrivateProfileStringA("BmpcutFile", "File00", nullptr, cgFile, 256, iniPath.c_str());
	tlog::Log("stack %s cg='%s' hasReader=%d", iniPath.c_str(), cgFile, readCg ? 1 : 0);
	if(cg && cgFile[0])
	{
		const std::string full = folder + "\\" + cgFile;
		bool ok = false;
		if(readCg)
		{
			std::vector<uint8_t> bytes;
			{ tlog::Scope _t("cg.read"); ok = readCg(cgFile, bytes); }
			if(ok) { tlog::Scope _t("cg.loadFromMemory"); ok = cg->loadFromMemory(bytes.data(), (unsigned)bytes.size()); }
		}
		else { tlog::Scope _t("cg.load"); ok = cg->load(full.c_str()); }
		if(ok) { tlog::Scope _t("cg.pups"); cg->loadPupsPalettes(full.substr(0, full.find_last_of("."))); }
	}
	return true;
}

bool LoadChrHA6FromIni(FrameData *framedata, CG *cg, const std::string& iniPath, std::string* outTopHA6Path, Parts* parts, std::string* outPATPath)
{
	// Load only the project's own file (the save target above), e.g.
	// chrNNN_7.ha6 for an MBTL variant project.
	t_stackFallbacks.clear();
	std::vector<std::string> ha6Names = ReadDataFileList(iniPath);
	if(ha6Names.size() < 2)
		return false;
	const int target = FrameData::StackSaveTarget(ha6Names);
	if(target < 0 || ha6Names[target].empty())
		return false;

	std::string folder = iniPath.substr(0, iniPath.find_last_of("\\/"));
	std::string ha6fullpath = folder + "\\" + ha6Names[target];
	if(!framedata->load(StackFilePath(folder, iniPath, ha6Names[target]).c_str(), 0))
		return false;

	if(outTopHA6Path)
		*outTopHA6Path = ha6fullpath;

	LoadCgAndPat(cg, folder, iniPath, parts, outPATPath);
	return true;
}

bool AddHA6ToTxt(const std::string& txtPath, const std::string& ha6Filename)
{
	// Read the current file count
	int fileNum = GetPrivateProfileIntA("DataFile", "FileNum", 0, txtPath.c_str());
	if(fileNum == 0)
		return false;  // Invalid .txt file

	// Increment file count
	int newFileNum = fileNum + 1;
	std::stringstream fileNumStr;
	fileNumStr << newFileNum;

	// Write new file count
	if(!WritePrivateProfileStringA("DataFile", "FileNum", fileNumStr.str().c_str(), txtPath.c_str()))
		return false;

	// Add new HA6 file entry
	std::stringstream fileKey;
	fileKey << "File" << std::setfill('0') << std::setw(newFileNum >= 100 ? 3 : 2) << fileNum;  // Use old fileNum as index

	if(!WritePrivateProfileStringA("DataFile", fileKey.str().c_str(), ha6Filename.c_str(), txtPath.c_str()))
		return false;

	return true;
}
