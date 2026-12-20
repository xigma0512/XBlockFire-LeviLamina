#include "xbf/game/player/BotManager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/server/SimulatedPlayer.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <utility>

namespace xbf::game::BotManager {

namespace {

constexpr int         RESPAWN_DELAY_TICKS = 20;
constexpr char const* NAME_PREFIX         = "Bot";

std::vector<std::pair<std::string, PlayerId>> gBots; // spawn order
Subs                                          gSubs;

SimulatedPlayer* asSimulated(Player* player) {
    if (!player || !player->isSimulatedPlayer()) return nullptr;
    return static_cast<SimulatedPlayer*>(player);
}

std::optional<PlayerId> idByName(std::string const& name) {
    for (auto const& [n, id] : gBots)
        if (n == name) return id;
    return std::nullopt;
}

void forget(PlayerId id) {
    std::erase_if(gBots, [id](auto const& e) { return e.second == id; });
}

// Outside a match (idle / blank phase) nothing resets a player's game mode, and the lobby world is creative.
bool inLobby() {
    auto id = PhaseManager::getPhase().phaseId();
    return id.ends_with(".idle") || id == "blank";
}

std::string nextName() {
    for (int n = 1;; ++n) {
        std::string name = NAME_PREFIX + std::to_string(n);
        if (!idByName(name) && !findPlayerByName(name)) return name;
    }
}

} // namespace

void init() {
    // A bot has no client to press "Respawn": respawn it shortly after death, like a player would.
    gSubs.add(events::playerDie(), [](Player& dead, Actor*) {
        if (!isBot(dead)) return;
        PlayerId id = idOf(dead);
        scheduler().runTimeout(
            [id] {
                auto* sim = asSimulated(findPlayer(id));
                if (!sim || sim->isAlive() || !sim->simulateRespawn()) return;
                // In a match the game keeps the dead bot a spectator until the next round, exactly like a
                // player; in the lobby make it killable again.
                if (inLobby()) setGameMode(*sim, GameMode::Adventure);
                logger().info("Bot {} respawned", nameOf(*sim));
            },
            RESPAWN_DELAY_TICKS
        );
    });

    // Covers every way a bot can leave (BotManager::remove, /kick, ...).
    gSubs.add(events::playerLeave(), [](Player& player) { forget(idOf(player)); });
}

void shutdown() {
    removeAll();
    gSubs.clear();
    gBots.clear();
}

std::optional<std::string> add(TeamEnum team, std::optional<Vec3> const& pos) {
    std::string name = nextName();
    auto        sim  = SimulatedPlayer::create(name, pos.value_or(defaultSpawnLocation()), 0);
    if (!sim) return std::nullopt;

    Player& player = *sim;
    gBots.emplace_back(name, idOf(player));

    // SimulatedPlayers never send SetLocalPlayerAsInitialized, so LeviLamina's PlayerJoinEvent does not fire:
    // run the same join path a real player goes through (room join, lobby inventory, HUD setup).
    events::playerJoin().emit(player);
    RoomCommand::adminSelectTeam({&player}, toString(team));
    // The lobby world is creative (invulnerable); bots must be killable. Match phases set modes themselves.
    setGameMode(player, GameMode::Adventure);
    return name;
}

bool remove(std::string const& name) {
    auto id = idByName(name);
    if (!id) return false;
    if (auto* sim = asSimulated(findPlayer(*id))) sim->simulateDisconnect(); // fires playerLeave -> forget()
    forget(*id);
    return true;
}

int removeAll(std::optional<TeamEnum> team) {
    std::vector<std::string> names;
    for (auto const& [name, id] : gBots) {
        if (team) {
            auto* player = findPlayer(id);
            if (!player || !MemberManager::includePlayer(*player) || MemberManager::getPlayerTeam(*player) != *team)
                continue;
        }
        names.push_back(name);
    }
    int removed = 0;
    for (auto const& name : names)
        if (remove(name)) ++removed;
    return removed;
}

std::vector<std::string> list() {
    std::vector<std::string> names;
    for (auto const& [name, id] : gBots) names.push_back(name);
    return names;
}

bool isBot(Player const& player) {
    PlayerId id = idOf(player);
    return std::ranges::any_of(gBots, [id](auto const& e) { return e.second == id; });
}

} // namespace xbf::game::BotManager
