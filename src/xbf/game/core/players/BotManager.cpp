#include "xbf/game/core/players/BotManager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/PlayerEntry.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <set>
#include <utility>

namespace xbf::game::BotManager {

namespace {

constexpr int         RESPAWN_DELAY_TICKS = 20;
constexpr char const* NAME_PREFIX         = "Bot";

std::vector<std::pair<std::string, PlayerId>> gBots; // spawn order
std::set<std::string>                         gLeft; // names that bots have had
Subs                                          gSubs;

std::optional<PlayerId> idByName(std::string const& name) {
    for (auto const& [n, id] : gBots)
        if (n == name) return id;
    return std::nullopt;
}

void forget(PlayerId id) {
    std::erase_if(gBots, [id](auto const& e) { return e.second == id; });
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
                auto* bot = findPlayer(id);
                if (!bot || !respawnSimulated(*bot)) return;
                // In a match the game keeps the dead bot a spectator until the next round, exactly like a
                // player; outside a match nothing resets the mode (the lobby world is creative): make it killable again.
                if (Rooms::of(*bot).phases().inLobby()) setGameMode(*bot, GameMode::Adventure);
                logger().info("Bot {} respawned", nameOf(*bot));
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
    gLeft.clear();
}

std::optional<std::string> add(TeamEnum team, std::optional<Vec3> const& pos, RoomId room) {
    std::string name = nextName();
    auto*       bot  = spawnSimulatedPlayer(name, pos.value_or(defaultSpawnLocation()));
    if (!bot) return std::nullopt;

    Player& player = *bot;
    gBots.emplace_back(name, idOf(player));
    gLeft.insert(name);

    // SimulatedPlayers never send SetLocalPlayerAsInitialized, so LeviLamina's PlayerJoinEvent does not fire:
    // run the same join path a real player goes through (room join, lobby inventory, HUD setup).
    events::playerJoin().emit(player);
    if (MemberManager::roomOf(player) != room) {
        PlayerEntry::move(player, Rooms::get(room));
        if (pos && !Rooms::of(player).phases().matchRunning()) BodyPlacement::put(player, *pos);
    }
    TeamSelection::apply(player, team, true);
    // The lobby world is creative (invulnerable); bots must be killable. Match phases set modes themselves.
    if (!Rooms::of(player).phases().matchRunning()) setGameMode(player, GameMode::Adventure);
    return name;
}

bool remove(std::string const& name) {
    auto id = idByName(name);
    if (!id) return false;
    if (auto* bot = findPlayer(*id)) disconnectSimulated(*bot); // fires playerLeave -> forget()
    forget(*id);
    return true;
}

int removeAll() {
    int removed = 0;
    for (auto const& name : list()) // a copy: remove() changes gBots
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

bool isBotName(std::string const& name) { return gLeft.contains(name); }

} // namespace xbf::game::BotManager
