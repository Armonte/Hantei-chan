#ifndef COMMAND_FOLLOWUPS_H_GUARD
#define COMMAND_FOLLOWUPS_H_GUARD

// Command-file links between patterns (issue #143): which commands (_c.txt rows) start a
// pattern, and which patterns an IF 11 / IF 35 command check queues.
//
// Engine facts (MBAA.exe, Cond_Dispatch 0x4693E0 -> Cond_TryCommandFollowup 0x468D40):
//  - IF 11: command ID = p[0]; p[1] = when-gate; p[2] = frame. Called with one ID.
//    p[2] == 0 queues the command's pattern (command row "pattern" column) with priority p[7];
//    p[2] != 0 instead jumps to frame p[2] of the current pattern (no pattern change).
//  - IF 35: command IDs = p[1], p[2], p[3], p[4] (pushed as a 4-entry array), when-gate = (u8)p[0],
//    frame argument 0, so a matching command always queues its pattern (priority p[7]).
//  - IF 31: command ID = p[0], frame argument -1: input check only, never changes the pattern.
//  - Command ID 0 is skipped (never matches). Duplicate IDs: the first definition wins
//    (LoadCharacterCommandFile 0x46ba10, see cmdfile/cmd_document.h).
//  - Priority (5th argument, [edi+20h] = p[7]): 0 -> 5000, 1..9999 -> 5000 - v, 10000+ -> v - 10000.
#include <map>
#include <set>
#include <vector>

#include "framedata.h"

namespace cmdrefs {

// Header-only: IfDisplay (a header template) uses these from several build targets.

// Melty Blood command files (_c.txt) only; UNI2/UNIB/UNIST/MBTL have no command file and their
// IF 11/35 mean something else.
inline bool GameUsesCommandFile(Ha6Game g)
{
	return g == Ha6Game::Auto || g == Ha6Game::MBAACC;
}

// Command row for `id` (first definition wins). nullptr for id 0 or an unknown ID.
inline const Command* FindCommand(const std::vector<Command>& commands, int id)
{
	if (id == 0) return nullptr;
	for (const auto& cmd : commands)
		if (cmd.id == id) return &cmd;
	return nullptr;
}

// Whether condition `type` reads a command ID from parameter `param` (IF 11 p0, IF 31 p0, IF 35 p1..p4).
inline bool IsCommandParam(int type, int param)
{
	switch (type) {
	case 11: case 31: return param == 0;
	case 35: return param >= 1 && param <= 4;
	default: return false;
	}
}

struct Followup {
	int param = -1;      // parameter index holding the command ID
	int commandId = 0;
	int pattern = -1;    // the command's pattern (-1 when the ID is not in the command table)
	bool queued = false; // the engine queues `pattern` when the command matches
};

// The command IDs an IF 11 / IF 35 record checks (IDs of 0 skipped), with each one's pattern.
// Empty for any other type.
inline std::vector<Followup> ConditionFollowups(const Frame_IF& c, const std::vector<Command>& commands)
{
	std::vector<Followup> out;
	if (c.type != 11 && c.type != 35) return out;
	const bool queued = c.type == 35 || c.parameters[2] == 0;
	for (int param = 0; param < 5; ++param) {
		if (!IsCommandParam(c.type, param)) continue;
		const int id = c.parameters[param];
		if (id == 0) continue;
		Followup f;
		f.param = param;
		f.commandId = id;
		if (const Command* cmd = FindCommand(commands, id)) f.pattern = cmd->pattern;
		f.queued = queued && f.pattern >= 0;
		out.push_back(f);
	}
	return out;
}

// Effective commands (first definition of each ID) grouped by the pattern they start.
inline std::map<int, std::vector<const Command*>> CommandsByPattern(const std::vector<Command>& commands)
{
	std::map<int, std::vector<const Command*>> out;
	std::set<int> seen;
	for (const auto& cmd : commands) {
		if (!seen.insert(cmd.id).second) continue; // later duplicate: discarded by the engine
		if (cmd.pattern < 0) continue;
		out[cmd.pattern].push_back(&cmd);
	}
	return out;
}

} // namespace cmdrefs

#endif /* COMMAND_FOLLOWUPS_H_GUARD */
