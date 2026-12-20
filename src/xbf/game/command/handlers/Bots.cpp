#include "xbf/game/command/handlers/Bots.h"

#include "xbf/api/Actors.h"
#include "xbf/game/player/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

namespace xbf::game::BotCommand {

using RoomCommand::CommandResult;

namespace {

constexpr int MAX_BOTS_PER_COMMAND = 16;

CommandResult ok(std::string text) { return CommandResult{cat(FC::Gray, ">> ", FC::Yellow, text), 0}; }
CommandResult fail(std::string text) { return CommandResult{cat(FC::Gray, ">> ", FC::Red, text), 1}; }

} // namespace

CommandResult addBots(TeamEnum team, int count, std::optional<Vec3> const& pos) {
    if (count < 1) count = 1;
    if (count > MAX_BOTS_PER_COMMAND) return fail(L::translate("bot.too_many", MAX_BOTS_PER_COMMAND));

    std::string names;
    int         added = 0;
    for (int i = 0; i < count; ++i) {
        auto name = BotManager::add(team, pos);
        if (!name) break;
        names += (added ? ", " : "") + *name;
        ++added;
    }
    if (added == 0) return fail(L::translate("bot.add_failed"));
    return ok(L::translate("bot.added", added, L::translate(std::string("team.") + toString(team)), names));
}

CommandResult removeBot(std::string const& name) {
    if (!BotManager::remove(name)) return fail(L::translate("bot.not_found", name));
    return ok(L::translate("bot.removed", name));
}

CommandResult clearBots() {
    int removed = BotManager::removeAll();
    return ok(L::translate("bot.cleared", removed));
}

CommandResult listBots() {
    auto names = BotManager::list();
    if (names.empty()) return ok(L::translate("bot.list_empty"));

    std::string text = L::translate("bot.list_header", names.size());
    for (auto const& name : names) {
        std::string team = "?";
        if (auto* p = findPlayerByName(name); p && MemberManager::includePlayer(*p))
            team = L::translate(std::string("team.") + toString(MemberManager::getPlayerTeam(*p)));
        text += "\n" + cat(FC::White, " - ", name, FC::Gray, " [", team, "]");
    }
    return ok(text);
}

} // namespace xbf::game::BotCommand

// ---- command registration -------------------------------------------------------------------------------------
namespace xbf::game::BotCommand {
enum class BotTeamParam { Attacker, Defender };
} // namespace xbf::game::BotCommand

template <>
struct ll::command::enum_name<xbf::game::BotCommand::BotTeamParam> {
    static constexpr char const* value = "xblockfire:enum.bot_team";
};

namespace xbf::game::BotCommand {

// Command parameter structs need linkage (boost::pfr reflection): keep them out of the anonymous namespace.
struct BotAddParam {
    BotTeamParam team;
    int          count = 1;
};
struct BotRemoveParam {
    std::string name;
};

namespace {

void report(CommandOutput& output, CommandResult const& result) {
    if (result.status == 0) output.success(result.message);
    else output.error(result.message);
}

} // namespace

void registerCommands() {
    static bool registered = false;
    if (registered) return;
    registered = true;

    auto& registrar = ll::command::CommandRegistrar::getInstance(false);
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:bot.add",
            "[管理員] 新增測試用機器人",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<BotAddParam>().required("team").optional("count").execute(
            [](CommandOrigin const& origin, CommandOutput& output, BotAddParam const& p) {
                std::optional<Vec3> pos;
                if (Actor* entity = origin.getEntity()) pos = location(*entity);
                TeamEnum team = p.team == BotTeamParam::Attacker ? TeamEnum::Attacker : TeamEnum::Defender;
                report(output, addBots(team, p.count, pos));
            }
        );
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:bot.remove",
            "[管理員] 移除指定的機器人",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<BotRemoveParam>().required("name").execute(
            [](CommandOrigin const&, CommandOutput& output, BotRemoveParam const& p) { report(output, removeBot(p.name)); }
        );
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:bot.clear",
            "[管理員] 移除所有機器人",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) { report(output, clearBots()); });
    }
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:bot.list",
            "[管理員] 列出所有機器人",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload().execute([](CommandOrigin const&, CommandOutput& output) { report(output, listBots()); });
    }
}

} // namespace xbf::game::BotCommand
