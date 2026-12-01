#include "command_followups.h"

#include <set>

namespace cmdrefs {

bool GameUsesCommandFile(Ha6Game g)
{
	return g == Ha6Game::Auto || g == Ha6Game::MBAACC;
}

const Command* FindCommand(const std::vector<Command>& commands, int id)
{
	if (id == 0) return nullptr;
	for (const auto& cmd : commands)
		if (cmd.id == id) return &cmd;
	return nullptr;
}

bool IsCommandParam(int type, int param)
{
	switch (type) {
	case 11: case 31: return param == 0;
	case 35: return param >= 1 && param <= 4;
	default: return false;
	}
}

std::vector<Followup> ConditionFollowups(const Frame_IF& c, const std::vector<Command>& commands)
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

std::map<int, std::vector<const Command*>> CommandsByPattern(const std::vector<Command>& commands)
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
