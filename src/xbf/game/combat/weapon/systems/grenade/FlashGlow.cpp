#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace xbf::game::FlashGlow {

namespace {
constexpr int UPDATE_INTERVAL = 2; // ticks

struct Glow {
    double dimsAt = 0; // tick
    double endsAt = 0;
};
struct Blinded {
    Glow light;
    Glow screen; // of the last flash alone: a new white screen takes the place of the old one
};
std::unordered_map<PlayerId, Blinded> glows;
TaskId                                task = kNoTask;
Subs                                  subs;

void setLevel(Player& player, int level) {
    if (prop::nativeInt(player, prop::kFlashGlow).value_or(0) != level) prop::setNative(player, prop::kFlashGlow, level);
}

void whiteScreen(Player& player, double fadeIn, double hold, double fadeOut) {
    cameraFade(player, (float)fadeIn, (float)hold, (float)fadeOut, 1.0f, 0.95f, 0.95f);
}

int levelOf(Glow const& glow, double now) {
    if (now <= glow.dimsAt) return LEVELS;
    return std::clamp((int)std::ceil(LEVELS * (glow.endsAt - now) / (glow.endsAt - glow.dimsAt)), 0, LEVELS);
}

void update() {
    auto now = (double)scheduler().currentTick();
    for (auto it = glows.begin(); it != glows.end();) {
        auto* player = findPlayer(it->first);
        // the dead do not take it to their next life
        int level = player && prop::isAlive(*player).value_or(false) ? levelOf(it->second.light, now) : 0;
        if (player) setLevel(*player, level);
        it = level > 0 ? std::next(it) : glows.erase(it);
    }
}
} // namespace

void init() {
    task = scheduler().runInterval(update, UPDATE_INTERVAL);
    // the property is saved with the player: somebody may have left while glowing
    subs.add(events::playerJoin(), [](Player& player) { setLevel(player, 0); });
}

void shutdown() {
    if (task != kNoTask) scheduler().clearRun(task);
    task = kNoTask;
    subs.clear();
    for (auto const& [id, glow] : glows) {
        if (auto* player = findPlayer(id)) setLevel(*player, 0);
    }
    glows.clear();
}

void start(Player& player, double hold, double fadeOut) {
    double dimsAt = (double)scheduler().currentTick() + hold * 20;
    double endsAt = dimsAt + std::max(0.05, fadeOut) * 20;
    // a second, weaker flash does not shorten the light of the first one
    auto& [light, screen] = glows[idOf(player)];
    light                 = {std::max(light.dimsAt, dimsAt), std::max(light.endsAt, endsAt)};
    screen                = {dimsAt, endsAt};
    setLevel(player, LEVELS);
    whiteScreen(player, 0.1, hold, fadeOut);
}

double endsAt(Player const& player) {
    auto it = glows.find(idOf(player));
    return it == glows.end() ? 0 : it->second.screen.endsAt;
}

bool showTo(Player& viewer, Player const& mate) {
    auto it  = glows.find(idOf(mate));
    auto now = (double)scheduler().currentTick();
    // A fade always begins at full white: not for somebody who already sees more than half.
    if (it == glows.end() || levelOf(it->second.screen, now) * 2 <= LEVELS) return false;
    auto const& glow = it->second.screen;
    whiteScreen(viewer, 0.1, std::max(0.0, glow.dimsAt - now) / 20, (glow.endsAt - std::max(now, glow.dimsAt)) / 20);
    return true;
}

void clearScreen(Player& viewer) { cameraFade(viewer, 0, 0, 0.25f, 0, 0, 0); } // takes the place of the one that is running

} // namespace xbf::game::FlashGlow
