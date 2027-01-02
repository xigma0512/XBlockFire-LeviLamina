#include "xbf/game/command/handlers/Bots.h"

#include "xbf/api/Actors.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/core/Room.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/command/EnumName.h"
#include "mc/server/commands/CommandFlag.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

namespace xbf::game::BotCommand {

namespace {
constexpr int MAX_BOTS_PER_COMMAND = 16;
} // namespace

CommandResult addBots(Room& room, TeamEnum team, int count, std::optional<Vec3> const& pos) {
    if (room.id() == kLobbyRoom) return CommandResult::fail(L::translate("command.in_lobby"));
    if (MatchSettings::get().rooms.autoBots) return CommandResult::fail(L::translate("bot.auto_on"));
    if (count < 1) count = 1;
    if (count > MAX_BOTS_PER_COMMAND) return CommandResult::fail(L::translate("bot.too_many", MAX_BOTS_PER_COMMAND));

    std::string names;
    int         added = 0;
    for (int i = 0; i < count; ++i) {
        auto name = BotManager::add(team, pos, room.id());
        if (!name) break;
        names += (added ? ", " : "") + *name;
        ++added;
    }
    if (added == 0) return CommandResult::fail(L::translate("bot.add_failed"));
    return CommandResult::ok(L::translate("bot.added", added, L::translate(std::string("team.") + toString(team)), names));
}

CommandResult removeBot(std::string const& name) {
    if (!BotManager::remove(name)) return CommandResult::fail(L::translate("bot.not_found", name));
    return CommandResult::ok(L::translate("bot.removed", name));
}

CommandResult clearBots(Room* room) {
    int removed = 0;
    for (auto const& name : BotManager::list()) { // a copy: remove() changes it
        auto* bot = findPlayerByName(name);
        if (room && (!bot || MemberManager::roomOf(*bot) != room->id())) continue;
        if (BotManager::remove(name)) ++removed;
    }
    return CommandResult::ok(L::translate("bot.cleared", removed));
}

CommandResult listBots() {
    auto names = BotManager::list();
    if (names.empty()) return CommandResult::ok(L::translate("bot.list_empty"));

    std::string text = L::translate("bot.list_header", names.size());
    for (auto const& name : names) {
        std::string team = "?";
        int         room = 1;
        if (auto* p = findPlayerByName(name); p && MemberManager::includePlayer(*p)) {
            team = L::translate(std::string("team.") + toString(MemberManager::getPlayerTeam(*p)));
            room = MemberManager::roomOf(*p) + 1;
        }
        text += "\n" + cat(FC::White, " - ", name, FC::Gray, " [", L::translate("bot.room", room), " ", team, "]");
    }
    return CommandResult::ok(text);
}

CommandResult setBotsActive(bool active) {
    BotBrain::setActive(active);
    return CommandResult::ok(L::translate(active ? "bot.active" : "bot.passive"));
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
struct BotActiveParam {
    bool active;
};

void registerCommands() {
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
                TeamEnum team   = p.team == BotTeamParam::Attacker ? TeamEnum::Attacker : TeamEnum::Defender;
                auto*    player = asPlayer(origin.getEntity());
                report(output, addBots(player ? Rooms::of(*player) : Rooms::get(kFirstRoom), team, p.count, pos));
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
        cmd.overload().execute([](CommandOrigin const& origin, CommandOutput& output) {
            auto* player = asPlayer(origin.getEntity()); // the console means every room
            report(output, clearBots(player ? &Rooms::of(*player) : nullptr));
        });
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
    {
        auto& cmd = registrar.getOrCreateCommand(
            "xblockfire:bot.active",
            "[管理員] 機器人是否會參與比賽（移動、開槍、安裝與拆除 C4）",
            CommandPermissionLevel::GameDirectors,
            CommandFlagValue::None
        );
        cmd.overload<BotActiveParam>().required("active").execute(
            [](CommandOrigin const&, CommandOutput& output, BotActiveParam const& p) { report(output, setBotsActive(p.active)); }
        );
    }
}

} // namespace xbf::game::BotCommand
