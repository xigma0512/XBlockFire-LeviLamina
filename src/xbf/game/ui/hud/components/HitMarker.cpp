#include "xbf/game/ui/hud/components/HitMarker.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/Lifetime.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace xbf::game::HitMarker {

namespace {

enum class Kind { Hit, Kill };

// Ticks after which each step of a mark ends: there at once, then two steps of a quick fade.
constexpr int HIT_STEPS[]  = {2, 3, 4};
constexpr int KILL_STEPS[] = {4, 5, 6};

struct State {
    Kind          kind   = Kind::Hit;
    std::uint64_t marked = 0; // tick
};

std::map<PlayerId, State> states; // by who sees it
Subs                      gSubs;

// The step of the mark now; nothing after the last.
std::optional<int> stepOf(State const& state) {
    auto const& steps = state.kind == Kind::Hit ? HIT_STEPS : KILL_STEPS;
    int         age   = (int)(scheduler().currentTick() - state.marked);
    for (int step = 0; step < 3; ++step)
        if (age < steps[step]) return step;
    return std::nullopt;
}

std::string textOf(State const& state) {
    auto step = stepOf(state);
    return step ? "§m§" + std::to_string((int)state.kind) + "§" + std::to_string(*step) + "§r" : std::string();
}

// The player and whoever sees through the player's eyes.
std::vector<Player*> viewersOf(Player& player) {
    std::vector<Player*> viewers{&player};
    for (auto* other : allPlayers())
        if (TeammateView::watchedBy(*other) == &player) viewers.push_back(other);
    return viewers;
}

void mark(std::vector<Player*> const& viewers, Kind kind) {
    for (auto* viewer : viewers) {
        auto& state = states[idOf(*viewer)];
        if (kind == Kind::Hit && state.kind == Kind::Kill && stepOf(state)) continue; // that of the kill stays
        state = {kind, scheduler().currentTick()};
    }
}

void onHurt(PlayerHurtEvent const& ev) {
    // Not for fire and explosions: whoever throws blindly would learn that somebody is there.
    if (ev.direct) mark(viewersOf(ev.attacker), Kind::Hit);
}

void onKill(KillConfirmedEvent const& ev) {
    auto viewers = viewersOf(ev.killer);
    mark(viewers, Kind::Kill);
    spawnParticleFor(viewers, "xblockfire:kill_burst", math::add(ev.place, Vec3{0, 1, 0}));
}

void update() {
    std::erase_if(states, [](auto const& entry) {
        auto const& [id, state] = entry;
        auto  text              = textOf(state);
        auto* viewer            = findPlayer(id);
        if (viewer) HudDriver::setOverlay(*viewer, text);
        return !viewer || text.empty();
    });
}

} // namespace

void init() {
    gSubs.add(gameEvents::playerHurt(), onHurt);
    gSubs.add(gameEvents::killConfirmed(), onKill);
    gSubs.add(events::tick(), update);
}

void shutdown() {
    gSubs.clear();
    states.clear();
}

} // namespace xbf::game::HitMarker
