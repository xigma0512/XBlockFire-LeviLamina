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
constexpr int    UPDATE_INTERVAL = 2;   // ticks
constexpr double FADE_IN         = 0.1; // seconds, before the white screen holds

struct Glow {
    double dimsAt = 0; // tick
    double endsAt = 0;
};
std::unordered_map<PlayerId, Glow> glows;
TaskId                             task = kNoTask;
Subs                               subs;

void setLevel(Player& player, int level) {
    if (prop::nativeInt(player, prop::kFlashGlow).value_or(0) != level) prop::setNative(player, prop::kFlashGlow, level);
}

void whiteScreen(Player& player, double fadeIn, double hold, double fadeOut) {
    cameraFade(player, (float)fadeIn, (float)hold, (float)fadeOut, 1.0f, 0.95f, 0.95f);
}

double shareOf(Glow const& glow, double now) {
    if (now <= glow.dimsAt) return 1;
    return std::clamp((glow.endsAt - now) / (glow.endsAt - glow.dimsAt), 0.0, 1.0);
}

int levelOf(Glow const& glow, double now) { return (int)std::ceil(LEVELS * shareOf(glow, now)); }

void update() {
    auto now = (double)scheduler().currentTick();
    for (auto it = glows.begin(); it != glows.end();) {
        auto* player = findPlayer(it->first);
        // the dead do not take it to their next life
        int level = player && prop::isAlive(*player).value_or(false) ? levelOf(it->second, now) : 0;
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
    // A second, weaker flash does not shorten the first one: neither the light nor the screen, see cameraFade().
    auto& glow = glows[idOf(player)];
    glow       = {std::max(glow.dimsAt, dimsAt), std::max(glow.endsAt, endsAt)};
    setLevel(player, LEVELS);
    whiteScreen(player, FADE_IN, hold, fadeOut);
}

double endsAt(Player const& player) {
    auto it = glows.find(idOf(player));
    return it == glows.end() ? 0 : it->second.endsAt + FADE_IN * 20;
}

double whiteness(Player const& player) {
    auto it = glows.find(idOf(player));
    return it == glows.end() ? 0 : shareOf(it->second, (double)scheduler().currentTick());
}

} // namespace xbf::game::FlashGlow
