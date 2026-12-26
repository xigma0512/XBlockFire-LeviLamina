#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"

#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <array>
#include <unordered_map>

namespace xbf::game::FirePrediction {

namespace {
constexpr const char* kPredictGun = "player:predict_gun"; // enum: "none" or the gun type id (ak47, p90, ...)
constexpr const char* kNone       = "none";

bool   enabled() { return WeaponSettings::get().clientPredictedFire; }
TaskId gTask = kNoTask;
Subs   gSubs;

// Per player, whether player:predict_gun was set (not "none") at each of the last kHistory ticks.
constexpr std::uint64_t kHistory = 64;
struct History {
    std::array<bool, kHistory>          fireable{};
    std::array<std::uint64_t, kHistory> tick{};
};
std::unordered_map<PlayerId, History> gHistory;

// The gun a trigger press would fire right now, or "none".
std::string fireableGun(Player& player) {
    if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return kNone;
    if (gunRuntimeState().isReloading(idOf(player))) return kNone;

    auto const* handItem = getPlayerHandItem(player);
    if (!handItem) return kNone;
    auto actor = ActorManager::getActor(*handItem);
    if (!actor) return kNone;
    // Release-to-fire (AWP, SSG 08) is not predicted: the client could not reliably tell a scoped release from the server's
    // shot, so the shooter gets the server's sound.
    auto const& fire = actor->config.fire;
    if (fire.releaseToFire) return kNone;
    // Guns that are tapped quickly (pistols, burst, Sawed-off) are not predicted either: rapid taps land on the cooldown
    // edge, where the server cannot tell whether the client predicted (doubled or lost sounds), so the shooter gets the
    // server's sound. Keep in step with the "server" guns in tools/rp/gen_rp.py.
    constexpr int kSlowestTap = 600; // ms
    if (fire.mode != FireModeEnum::FullyAuto && fire.rate <= kSlowestTap) return kNone;
    if (actor->ammo <= 0) return kNone;
    if (!GunRaiseSystem::isRaised(player)) return kNone;
    if (actor->fireCooldownLeft() > 0) return kNone;
    // The client knows one pitch only: a wide shot gets the lower sound of the server.
    if (!Recoil::climbs(*actor) && ShotSpread::of(player, *actor, actor->sprayLength() + 1).wide()) return kNone;

    return actor->config.id;
}

void update() {
    for (auto* player : allPlayers()) {
        std::string gun = enabled() && MemberManager::includePlayer(*player) ? fireableGun(*player) : kNone;
        if (prop::nativeString(*player, kPredictGun).value_or(kNone) != gun) prop::setNative(*player, kPredictGun, gun);
        auto  now = scheduler().currentTick();
        auto& h   = gHistory[idOf(*player)];
        h.fireable[now % kHistory] = gun != kNone;
        h.tick[now % kHistory]     = now;
    }
}
} // namespace

void init() {
    gTask = scheduler().runInterval(update, 1);
    gSubs.add(events::playerLeave(), [](Player& player) { gHistory.erase(idOf(player)); });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
    for (auto* player : allPlayers()) prop::setNative(*player, kPredictGun, std::string(kNone));
    gHistory.clear();
}

bool predictsFor(Player& player) {
    if (!enabled()) return false;
    // The client decided with the value it had when the trigger went down. A press reaching the server now was made
    // about half a round trip ago, against a value the server published about half a round trip before that (+ the
    // tick it takes to sync). The shot was predicted for sure only if the value was set over that whole window, with
    // a tick of slack each way; at a state edge the server plays the sound itself (at worst doubled, never silent).
    auto it = gHistory.find(idOf(player));
    if (it == gHistory.end()) return false;
    auto now     = scheduler().currentTick();
    auto rttTick = static_cast<std::uint64_t>((pingOf(player).value_or(0) + 25) / 50);
    // back 0 = this tick: not recorded yet when the press is handled, and never seen by the client anyway
    for (std::uint64_t back = std::max<std::uint64_t>(rttTick, 1); back <= rttTick + 2; ++back) {
        if (back >= kHistory || back > now) return false;
        auto t = now - back;
        if (it->second.tick[t % kHistory] != t || !it->second.fireable[t % kHistory]) return false;
    }
    return true;
}

void suppress(Player& player) {
    if (prop::nativeString(player, kPredictGun).value_or(kNone) != kNone) prop::setNative(player, kPredictGun, std::string(kNone));
    gHistory.erase(idOf(player));
}

} // namespace xbf::game::FirePrediction
