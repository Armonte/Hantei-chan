#include "se_browser.h"
#include "../ui/ui_style.h"

#include "../filedialog.h"
#include "../i18n.h"
#include "../mbaacc_pack.h"
#include "../misc.h"       // sj2utf8 / utf82sj
#include "../png_writer.h" // BrowseForFolderUtf8

#define STB_VORBIS_HEADER_ONLY
#include "../../third_party/stb_vorbis/stb_vorbis.c"

#include <imgui.h>
#include <imgui_internal.h> // ArrowButtonEx

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace sebrowse {

namespace {

uint32_t U32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

bool ReadLoose(const fs::path& p, std::vector<uint8_t>& out)
{
	std::ifstream f(p, std::ios::binary);
	if (!f) return false;
	out.assign(std::istreambuf_iterator<char>(f), {});
	return true;
}

std::string Lower(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return s;
}

// Ogg Vorbis bytes as a 16-bit PCM WAVE file.
bool OggToWav(const std::vector<uint8_t>& ogg, std::vector<uint8_t>& wav)
{
	int channels = 0, rate = 0;
	short* pcm = nullptr;
	const int frames = stb_vorbis_decode_memory(ogg.data(), static_cast<int>(ogg.size()), &channels, &rate, &pcm);
	if (frames <= 0 || channels <= 0 || !pcm) { free(pcm); return false; }
	const uint32_t align = static_cast<uint32_t>(channels) * 2, len = static_cast<uint32_t>(frames) * align;
	wav.resize(44 + len);
	uint8_t* h = wav.data();
	auto u32 = [&](int at, uint32_t v) { for (int i = 0; i < 4; i++) h[at + i] = static_cast<uint8_t>(v >> (8 * i)); };
	auto u16 = [&](int at, uint32_t v) { for (int i = 0; i < 2; i++) h[at + i] = static_cast<uint8_t>(v >> (8 * i)); };
	std::memcpy(h, "RIFF", 4); u32(4, 36 + len); std::memcpy(h + 8, "WAVEfmt ", 8);
	u32(16, 16); u16(20, 1); u16(22, channels); u32(24, rate); u32(28, rate * align); u16(32, align); u16(34, 16);
	std::memcpy(h + 36, "data", 4); u32(40, len);
	std::memcpy(h + 44, pcm, len);
	free(pcm);
	return true;
}

constexpr int kUniversalSounds = 200;   // LoadAllSoundEffects, MBAA.exe 0x4DDA10

} // namespace

WavInfo InspectWav(const std::vector<uint8_t>& b)
{
	WavInfo w;
	if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) return w;
	size_t at = 12, dataAt = 0, dataLen = 0;
	int fmt = 0, align = 0;
	while (at + 8 <= b.size()) {
		const uint32_t len = U32(&b[at + 4]);
		if (!std::memcmp(&b[at], "fmt ", 4) && at + 8 + 16 <= b.size()) {
			fmt = U16(&b[at + 8]);
			w.channels = U16(&b[at + 10]);
			w.rate = static_cast<int>(U32(&b[at + 12]));
			align = U16(&b[at + 20]);
			w.bits = U16(&b[at + 22]);
		} else if (!std::memcmp(&b[at], "data", 4)) {
			dataAt = at + 8;
			dataLen = std::min<size_t>(len, b.size() - dataAt);
		}
		at += 8 + len + (len & 1);
	}
	if (!w.rate || !align || !dataAt) return w;
	w.ok = true;
	w.seconds = static_cast<double>(dataLen / align) / w.rate;
	if (fmt == 1 && w.bits == 16) {
		int peak = 0;
		for (size_t i = dataAt; i + 1 < dataAt + dataLen; i += 2) peak = std::max(peak, std::abs(static_cast<int>(static_cast<int16_t>(U16(&b[i])))));
		w.peakDb = peak ? 20.0 * std::log10(peak / 32768.0) : -120.0;
	}
	return w;
}

bool Window::readGameFile(const std::string& rel, std::vector<uint8_t>& out, std::string* source) const
{
	if (ReadLoose(fs::u8path(m_game) / fs::u8path(rel), out)) {
		if (source) *source = TXT("loose");
		return true;
	}
	for (const auto& a : m_packs) {
		const mbpack::Entry* e = a.find(rel);
		if (!e || !a.read(*e, out, a.detectMode())) continue;
		if (source) *source = fs::path(a.path()).filename().u8string();
		return true;
	}
	if (source) source->clear();
	return false;
}

bool Window::readSound(const std::string& stem, std::vector<uint8_t>& wav, std::string* rel, std::string* source) const
{
	std::vector<uint8_t> ogg;
	if (readGameFile(stem + ".ogg", ogg, source)) {
		if (rel) *rel = stem + ".ogg";
		return OggToWav(ogg, wav);
	}
	if (rel) *rel = stem + ".wav";
	return readGameFile(stem + ".wav", wav, source);
}

void Window::fillSlot(Slot& s) const
{
	std::vector<uint8_t> wav;
	if (readSound(std::string("se/") + folder() + "/" + s.name, wav, &s.rel, &s.source)) s.info = InspectWav(wav);
}

std::string Window::playById(const std::string& gameDirUtf8, const std::string& characterFile, bool universal, int id)
{
	std::string err;
	if (m_game != gameDirUtf8 || m_chars.empty()) {
		if (!openGame(gameDirUtf8, &err)) return err;
		open = false;
	}
	char key[16];
	snprintf(key, sizeof key, "%03d", id);
	std::string stem;
	if (universal) {
		if (id < 0 || id >= kUniversalSounds) return TXT("No such sound file.");
		stem = std::string("se/normal_se/SE") + key;
	} else {
		// "arc_0.txt" -> the longest SeList name that starts it ("arc")
		const std::string file = Lower(fs::u8path(characterFile).filename().u8string());
		int best = -1;
		for (size_t i = 0; i < m_chars.size(); i++) {
			const std::string& c = m_chars[i];
			if (file.compare(0, c.size(), c) != 0 || (file.size() > c.size() && file[c.size()] != '_' && file[c.size()] != '.')) continue;
			if (best < 0 || c.size() > m_chars[best].size()) best = static_cast<int>(i);
		}
		if (best < 0) return TXT("No SeList for this character in the game folder.");
		if (m_current != best) selectCharacter(static_cast<size_t>(best));
		for (const auto& s : m_slots)
			if (std::atoi(s.key.c_str()) == id) stem = "se/battle_se/" + s.name;
		if (stem.empty()) return TXT("This sound ID is not in the character's SeList.");
	}
	return play(stem) ? std::string() : std::string(TXT("No such sound file."));
}

bool Window::openGame(const std::string& gameDirUtf8, std::string* error)
{
	const fs::path g = fs::u8path(gameDirUtf8);
	std::set<std::string> names;
	std::error_code ec;
	auto take = [&](const std::string& file) {
		const std::string low = Lower(file);
		if (low.size() > 11 && low.compare(low.size() - 11, 11, "_selist.txt") == 0) names.insert(low.substr(0, low.size() - 11));
	};
	for (auto it = fs::directory_iterator(g / "data", ec); it != fs::directory_iterator(); it.increment(ec)) {
		if (ec) break;
		take(it->path().filename().u8string());
	}
	std::vector<mbpack::Archive> packs;
	auto files = mbpack::FindPacks(g.wstring());
	std::sort(files.rbegin(), files.rend());
	for (const auto& p : files) {
		mbpack::Archive a;
		std::string err;
		if (!a.open(p, err)) continue;
		for (const auto& e : a.entries())
			if (Lower(e.relativePath()).rfind("data/", 0) == 0) take(e.name);
		packs.push_back(std::move(a));
	}
	if (names.empty()) {
		if (error) *error = std::string(TXT("No *_SeList.txt (loose or packed) in")) + " " + gameDirUtf8;
		return false;
	}
	m_game = gameDirUtf8;
	m_packs = std::move(packs);
	if (m_outDir.empty()) m_outDir = gameDirUtf8;
	m_chars.assign(names.begin(), names.end());
	m_current = -1;
	m_universal = false;
	m_editRow = -1;
	m_slots.clear();
	open = true;
	return true;
}

bool Window::selectCharacter(size_t i)
{
	if (i >= m_chars.size()) return false;
	std::vector<uint8_t> bytes;
	if (!readGameFile("data/" + m_chars[i] + "_SeList.txt", bytes, &m_listSource)) {
		m_status = TXT("Cannot read the file.");
		m_statusError = true;
		return false;
	}
	m_list = bg::TextIni();
	m_list.LoadText(std::string(bytes.begin(), bytes.end()));
	m_current = static_cast<int>(i);
	m_universal = false;
	m_editRow = -1;
	rebuildSlots();
	return true;
}

bool Window::selectUniversal()
{
	m_list = bg::TextIni();
	m_listSource.clear();
	m_current = -1;
	m_universal = true;
	m_editRow = -1;
	rebuildSlots();
	return true;
}

void Window::rebuildSlots()
{
	m_slots.clear();
	if (m_universal) {
		for (int i = 0; i < kUniversalSounds; i++) {
			char key[16];
			snprintf(key, sizeof key, "%03d", i);
			Slot s;
			s.key = key;
			s.name = std::string("SE") + key;
			fillSlot(s);
			m_slots.push_back(std::move(s));
		}
		return;
	}
	static const std::regex slot(R"(^\s*(\d+)\s*=\s*([^\s/]+))");
	std::istringstream in(m_list.Text());
	std::string line;
	bool inList = false;
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		const size_t ns = line.find_first_not_of(" \t");
		if (ns != std::string::npos && line[ns] == '[') { inList = Lower(line.substr(ns, 8)) == "[selist]"; continue; }
		std::smatch m;
		if (!inList || !std::regex_search(line, m, slot)) continue;
		Slot s;
		s.key = m[1].str();
		s.name = m[2].str();
		std::string c;
		if (m_list.GetComment("SeList", s.key, c)) s.comment = sj2utf8(c);
		fillSlot(s);
		m_slots.push_back(std::move(s));
	}
}

bool Window::play(const std::string& stem)
{
	std::vector<uint8_t> wav;
	PlaySoundW(nullptr, nullptr, 0);
	if (!readSound(stem, wav, nullptr, nullptr)) { m_status = TXT("No such sound file."); m_statusError = true; return false; }
	m_playing = std::move(wav);
	return PlaySoundW(reinterpret_cast<LPCWSTR>(m_playing.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT) != 0;
}

void Window::draw()
{
	if (!open) {
		if (!m_playing.empty()) { PlaySoundW(nullptr, nullptr, 0); m_playing.clear(); }
		return;
	}
	ui::FitNextWindow(920, 600);
	if (!ImGui::Begin(LBL("Sound effects (SeList / se\\battle_se)"), &open)) {
		ImGui::End();
		return;
	}
	if (ImGui::Button(LBL("Open game folder..."))) {
		const std::string d = BrowseForFolderUtf8(m_game);
		std::string err;
		if (!d.empty() && !openGame(d, &err)) { m_status = err; m_statusError = true; }
	}
	ImGui::SameLine();
	if (ImGui::Button(LBL("Output folder..."))) {
		const std::string d = BrowseForFolderUtf8(m_outDir);
		if (!d.empty()) m_outDir = d;
	}
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("%s", TXT("Edited SeLists and replaced sounds are written here as loose files (data\\, se\\battle_se\\): the game folder, or a mod project's files folder."));
	ImGui::SameLine();
	ImGui::BeginDisabled(m_current < 0 || !m_list.IsDirty());
	if (ImGui::Button(LBL("Save SeList"))) {
		const fs::path out = fs::u8path(m_outDir) / "data" / fs::u8path(m_chars[m_current] + "_SeList.txt");
		std::error_code ec;
		fs::create_directories(out.parent_path(), ec);
		const bool ok = m_list.Save(out.string());
		m_status = ok ? std::string(TXT("Saved:")) + " " + out.u8string() : TXT("Save failed.");
		m_statusError = !ok;
	}
	ImGui::EndDisabled();
	ImGui::TextDisabled("%s %s | %s %s", TXT("game:"), m_game.empty() ? "-" : m_game.c_str(), TXT("output:"), m_outDir.empty() ? "-" : m_outDir.c_str());
	if (!m_status.empty()) ImGui::TextColored(m_statusError ? ImVec4(1, 0.45f, 0.4f, 1) : ImVec4(0.6f, 0.9f, 0.6f, 1), "%s", m_status.c_str());

	ImGui::BeginChild("##sechars", ImVec2(ui::Px(160), 0), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
	if (!m_chars.empty() && ImGui::Selectable(LBL("Universal (normal_se)"), m_universal) && !m_universal) {
		if (m_list.IsDirty()) { m_status = TXT("Save or revert the open file first."); m_statusError = true; }
		else selectUniversal();
	}
	for (size_t i = 0; i < m_chars.size(); i++) {
		if (ImGui::Selectable(m_chars[i].c_str(), static_cast<int>(i) == m_current)) {
			if (m_list.IsDirty() && static_cast<int>(i) != m_current) { m_status = TXT("Save or revert the open file first."); m_statusError = true; }
			else selectCharacter(i);
		}
	}
	ImGui::EndChild();
	ImGui::SameLine();
	ImGui::BeginChild("##seslots", ImVec2(0, 0));
	if (m_current >= 0 || m_universal) {
		if (m_universal) ImGui::TextDisabled("se\\normal_se, %zu %s", m_slots.size(), TXT("slots"));
		else ImGui::TextDisabled("%s_SeList.txt (%s), %zu %s", m_chars[m_current].c_str(), m_listSource.c_str(), m_slots.size(), TXT("slots"));
		ImGui::SameLine();
		if (m_list.IsDirty() && ImGui::SmallButton(LBL("Revert"))) selectCharacter(static_cast<size_t>(m_current));
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ui::Px(200));
		char f[64];
		snprintf(f, sizeof f, "%s", m_filter.c_str());
		if (ImGui::InputTextWithHint("##sefilter", TXT("filter"), f, sizeof f)) m_filter = f;
		ImGui::TextDisabled("%s", m_universal ? TXT("Click a row to play it.") : TXT("Click a row to play it. Double click a file name or comment to edit it."));
		std::string setKey, setName, setComment;
		bool doName = false, doComment = false;
		if (ImGui::BeginTable("##se", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable)) {
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn(TXT("Slot"), ImGuiTableColumnFlags_WidthFixed, 40);
			ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize(LBL("Replace"), nullptr, true).x + ImGui::GetFrameHeight() * 2.f + ImGui::GetStyle().ItemSpacing.x + ImGui::GetStyle().FramePadding.x * 4.f);
			ImGui::TableSetupColumn(TXT("File"), ImGuiTableColumnFlags_WidthFixed, 150);
			ImGui::TableSetupColumn(TXT("Length"), ImGuiTableColumnFlags_WidthFixed, 60);
			ImGui::TableSetupColumn(TXT("Peak"), ImGuiTableColumnFlags_WidthFixed, 70);
			ImGui::TableSetupColumn(TXT("From"), ImGuiTableColumnFlags_WidthFixed, 60);
			ImGui::TableSetupColumn(TXT("Comment"), ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableHeadersRow();
			for (size_t i = 0; i < m_slots.size(); i++) {
				const Slot& s = m_slots[i];
				if (!m_filter.empty() && s.key != m_filter && s.name.find(m_filter) == std::string::npos && s.comment.find(m_filter) == std::string::npos) continue;
				ImGui::PushID(static_cast<int>(i));
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				// The whole row plays its sound (#165); a double click on the name / comment cell edits it.
				const std::string stem = std::string("se/") + folder() + "/" + s.name;
				ImGui::AlignTextToFramePadding();
				if (ImGui::Selectable(s.key.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick,
					ImVec2(0, ImGui::GetFrameHeight()))) {
					const int column = ImGui::TableGetHoveredColumn();
					if (!m_universal && ImGui::IsMouseDoubleClicked(0) && (column == 2 || column == 6)) { m_editRow = static_cast<int>(i); m_editColumn = column; m_editFocus = true; }
					else if (!ImGui::IsMouseDoubleClicked(0) && !s.source.empty()) play(stem);
				}
				ImGui::TableNextColumn();
				ImGui::BeginDisabled(s.source.empty());
				if (ImGui::ArrowButtonEx("##play", ImGuiDir_Right, ImVec2(ImGui::GetFrameHeight() * 2.f, ImGui::GetFrameHeight()))) play(stem);
				ImGui::EndDisabled();
				ImGui::SameLine();
				if (ImGui::Button(LBL("Replace"))) {
					const std::string src = FileDialog(fileType::WAV);
					std::vector<uint8_t> wav;
					if (!src.empty() && ReadLoose(fs::u8path(src), wav)) {
						if (!InspectWav(wav).ok) { m_status = TXT("Not a WAVE file."); m_statusError = true; }
						else {
							const fs::path out = fs::u8path(m_outDir) / "se" / folder() / fs::u8path(s.name + ".wav");
							std::error_code ec;
							fs::create_directories(out.parent_path(), ec);
							const bool ok = WriteFileAtomic(out.string().c_str(), wav.data(), wav.size());
							m_status = ok ? std::string(TXT("Wrote")) + " " + out.u8string() : TXT("Save failed.");
							m_statusError = !ok;
							if (ok && s.rel.size() > 4 && s.rel.compare(s.rel.size() - 4, 4, ".ogg") == 0)
								m_status += std::string(". ") + TXT("The game still plays this sound's .ogg: it reads .ogg before .wav.");
							if (ok && fs::equivalent(fs::u8path(m_outDir), fs::u8path(m_game), ec)) rebuildSlots();
						}
					}
				}
				ImGui::TableNextColumn();
				if (m_editRow == static_cast<int>(i) && m_editColumn == 2) {
					char nb[64];
					snprintf(nb, sizeof nb, "%s", s.name.c_str());
					ImGui::SetNextItemWidth(-1);
					if (m_editFocus) { ImGui::SetKeyboardFocusHere(); m_editFocus = false; }
					ImGui::InputText("##name", nb, sizeof nb, ImGuiInputTextFlags_CharsNoBlank);
					if (ImGui::IsItemDeactivatedAfterEdit() && s.name != nb && nb[0]) { setKey = s.key; setName = nb; doName = true; }
					if (ImGui::IsItemDeactivated()) m_editRow = -1;
				} else ImGui::TextUnformatted(s.name.c_str());
				ImGui::TableNextColumn();
				if (s.info.ok) ImGui::Text("%.2f s", s.info.seconds);
				else ImGui::TextColored(ImVec4(1, 0.45f, 0.4f, 1), "%s", s.source.empty() ? TXT("missing") : TXT("bad"));
				ImGui::TableNextColumn();
				if (s.info.ok && s.info.bits == 16) {
					const ImVec4 c = s.info.peakDb > -0.1 ? ImVec4(1, 0.5f, 0.3f, 1) : ImVec4(0.75f, 0.75f, 0.75f, 1);
					ImGui::TextColored(c, "%.1f dB", s.info.peakDb);
					if (ImGui::IsItemHovered()) ImGui::SetTooltip("%d Hz, %d ch, %d-bit", s.info.rate, s.info.channels, s.info.bits);
				}
				ImGui::TableNextColumn();
				ImGui::TextDisabled("%s", s.source.c_str());
				ImGui::TableNextColumn();
				if (m_editRow == static_cast<int>(i) && m_editColumn == 6) {
					char cb[256];
					snprintf(cb, sizeof cb, "%s", s.comment.c_str());
					ImGui::SetNextItemWidth(-1);
					if (m_editFocus) { ImGui::SetKeyboardFocusHere(); m_editFocus = false; }
					ImGui::InputText("##comment", cb, sizeof cb);
					if (ImGui::IsItemDeactivatedAfterEdit() && s.comment != cb) { setKey = s.key; setComment = cb; doComment = true; }
					if (ImGui::IsItemDeactivated()) m_editRow = -1;
				} else ImGui::TextUnformatted(s.comment.c_str());
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		if (doName) { m_list.Set("SeList", setKey, setName); rebuildSlots(); }
		if (doComment) { m_list.SetComment("SeList", setKey, " " + utf82sj(setComment)); rebuildSlots(); }
	} else ImGui::TextDisabled("%s", TXT("Pick a character."));
	ImGui::EndChild();
	ImGui::End();
}

} // namespace sebrowse
