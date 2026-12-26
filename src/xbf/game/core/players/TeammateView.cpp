#include "xbf/game/core/players/TeammateView.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/gun/ScopeSystem.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <unordered_map>

namespace xbf::game::TeammateView {

namespace {
constexpr int DEATH_TICKS = 40; // of the picture of the own death
constexpr int BLACK_TICKS = 6;  // the last ones of them: the screen turns black
constexpr int SKIP_AFTER  = 12; // ticks: whoever dies while shooting does not want to skip it

constexpr float  EYES     = 1.62f; // above the feet, standing: the client puts the camera there
constexpr float  JUMP     = 4.0f;  // blocks in one tick: a teleport, not a movement
constexpr double TICK_MS  = 50;
constexpr int    REFRESH  = 5;     // ticks: whoever comes into range gets the entities anew, in full size
constexpr int    HOLD     = 20;    // ticks, longer than the death takes (PlayerDeathHandler)
constexpr int    USE_GAP  = 6;     // ticks: a button that is held down is used again and again
constexpr float  VOID     = -64;   // below this there is nothing to see of the own death

struct Pose {
    Vec3 feet{0, 0, 0};
    Vec2 rot{0, 0};
};

struct View {
    bool                    held = false; // the body belongs to the view: hidden, hovering, locked
    std::uint64_t           deadUntil = 0; // the own death is shown, 0: no longer
    Vec3                    place{0, 0, 0}; // of the death
    std::optional<PlayerId> target; // empty: the own death, or free flight
    Pose                    from, to; // the last tick
    double                  toMs = 0; // when `to` was taken
    Pose                    sent;
    double                  whiteUntil = 0;     // the end of the white screen that the viewer has, 0: none
    double                  blackUntil = 0;     // the same for the black one between the death and the teammate's view
    double                  flashSeen  = -1;    // FlashGlow::endsAt() of the target, already handled; -1: nothing yet
    int                     ownSlot    = 0;     // the selected one, before and after
    int                     hand       = 0;     // the selected one that the client was told
    std::uint64_t           handAt     = 0;     // and when
    bool                    other      = false; // changes with every new teammate, see copyState()
    std::uint64_t           diedAt     = 0;     // the target, not yet handled
    std::uint64_t           usedAt     = 0;
};

std::unordered_map<PlayerId, View> gViews;
TaskId                             gFineTask = kNoTask;
Subs                               gSubs;

std::uint64_t now() { return scheduler().currentTick(); }

// The eyes count: a crouching teammate has them lower, which the viewer's own body does not do.
Pose poseOf(Player const& target) { return {math::sub(headLocation(target), Vec3{0, EYES, 0}), rotation(target)}; }

Pose shownPose(View const& view) {
    float t    = (float)std::clamp((preciseClock::steadyMs() - view.toMs) / TICK_MS, 0.0, 1.0);
    auto  turn = std::remainder(view.to.rot.y - view.from.rot.y, 360.0f);
    return {
        Vec3{std::lerp(view.from.feet.x, view.to.feet.x, t), std::lerp(view.from.feet.y, view.to.feet.y, t),
             std::lerp(view.from.feet.z, view.to.feet.z, t)},
        Vec2{std::lerp(view.from.rot.x, view.to.rot.x, t), view.from.rot.y + turn * t}
    };
}

bool same(Pose const& a, Pose const& b) {
    return math::distance(a.feet, b.feet) < 0.001 && std::abs(a.rot.x - b.rot.x) < 0.01f
        && std::abs(std::remainder(a.rot.y - b.rot.y, 360.0f)) < 0.01f;
}

bool canWatch(Player const& viewer, Player const& mate) {
    return &viewer != &mate && MemberManager::isFighting(mate)
        && MemberManager::getPlayerTeam(mate) == MemberManager::getPlayerTeam(viewer);
}

// The next one in the order of the server's player list, or the previous one with step -1. Starts at the front when
// `from` has left.
Player* neighbour(Player const& viewer, std::optional<PlayerId> from, int step) {
    auto players = allPlayers();
    int  count   = (int)players.size();
    auto found   = std::ranges::find_if(players, [&](Player* player) { return idOf(*player) == from; });
    int  index   = found != players.end() ? (int)(found - players.begin()) : step > 0 ? -1 : 0;
    for (int i = 1; i <= count; ++i) {
        auto* mate = players[(std::size_t)(((index + i * step) % count + count) % count)];
        if (canWatch(viewer, *mate)) return mate;
    }
    return nullptr;
}

// ---- what changes for the viewer and for the others ----
void hideBody(Player& viewer, bool hidden) {
    for (auto* other : allPlayers())
        if (other != &viewer) setBodyShown(*other, viewer, !hidden);
}

// Not when the last teammate has died and now watches too.
void showAgain(Player& viewer, PlayerId id) {
    if (auto* target = findPlayer(id); target && !watchedBy(*target)) setBodyShown(viewer, *target, true);
}

template <class T>
void setChanged(Player& player, char const* name, T const& value) {
    if (auto old = getProperty(player, name); !old || *old != PropertyValue(value)) prop::setNative(player, name, value);
}

// ---- the hotbar ----
// Until then the client may still say something about the slot that it had before.
bool knowsHand(Player& viewer, View const& view) {
    return now() - view.handAt > (std::uint64_t)(pingOf(viewer).value_or(100) / TICK_MS + 2);
}

void selectHand(Player& viewer, View& view, int slot) {
    view.hand   = slot;
    view.handAt = now();
    selectSlot(viewer, slot);
}

// A picture of everything the teammate has, in the same slots; without a teammate there is nothing but the empty hand. Sends
// only what is different.
void showItems(Player& viewer, View const& view, Player* target) {
    for (int slot = 0; slot < kHotbarSize; ++slot) {
        auto        type   = target ? typeOf(getSlot(*target, slot)) : std::string();
        int         amount = target ? amountOf(getSlot(*target, slot)) : 0;
        auto const& shown  = getSlot(viewer, slot);
        if (type == ItemIds::Shop || type == ItemIds::LobbyMenu || type == ItemIds::AdminMenu) type.clear(); // they open something
        if (type.empty() && slot == view.hand) type = ItemIds::EmptyHand, amount = 1;
        if (type.empty() ? isEmpty(shown) : typeOf(shown) == type && amountOf(shown) == amount && prop::isShownItem(shown)) continue;
        ItemStack item;
        if (!type.empty()) {
            item = makeItem(ItemSpec{.type = type, .amount = amount, .lockMode = ItemLockMode::LockInSlot}); // cannot be dropped
            prop::markShownItem(item);
        }
        setSlotAlone(viewer, slot, item);
    }
}

// ---- the body ----
void hold(Player& viewer, View& view) {
    if (view.held) return;
    view.held    = true;
    view.ownSlot = selectedSlot(viewer);
    hideBody(viewer, true); // before the spectator turns into somebody the others can see
    setGameMode(viewer, GameMode::Adventure);
    setInputPermission(viewer, "movement", false);
    setInputPermission(viewer, "camera", false);
    setHovering(viewer, true);
    selectHand(viewer, view, view.ownSlot);
}

// Everything back to the player, whatever comes next.
void letGo(Player& viewer, View& view) {
    if (!view.held) return;
    view.held = false;
    if (view.target) {
        Sound::leaveEars(viewer);
        showAgain(viewer, *view.target);
        view.target.reset();
        ScopeSystem::watch(viewer, nullptr);
    }
    removeItems(viewer, [](ItemStack const& item, int) { return prop::isShownItem(item); });
    selectSlot(viewer, view.ownSlot);
    if (view.whiteUntil > (double)now()) FlashGlow::clearScreen(viewer);
    view.whiteUntil = 0;
    if (hasLivingBody(viewer)) resetHealthToMax(viewer);
    prop::setNative(viewer, prop::kView, 0);
    prop::setNative(viewer, prop::kCanUseItem, false);
    prop::setNative(viewer, prop::kItemRaised, true);
    prop::setNative(viewer, prop::kStateReload, std::string(GunReloadState::Idle));
    setHovering(viewer, false);
    setInputPermission(viewer, "movement", true);
    setInputPermission(viewer, "camera", true);
    hideBody(viewer, false);
}

void flyFreely(Player& viewer, View& view) {
    letGo(viewer, view);
    if (gameModeOf(viewer) != GameMode::Spectator) setGameMode(viewer, GameMode::Spectator);
}

void watch(Player& viewer, View& view, Player& target) {
    if (view.target == idOf(target)) return;
    hold(viewer, view);
    if (view.target) {
        Sound::leaveEars(viewer);
        showAgain(viewer, *view.target);
    }
    setBodyShown(viewer, target, false); // the camera is inside the head
    ScopeSystem::watch(viewer, &target);
    view.other     = !view.other;
    view.target    = idOf(target);
    view.diedAt    = 0;
    view.flashSeen = -1;
    view.from = view.to = poseOf(target);
    selectHand(viewer, view, selectedSlot(target));
    showItems(viewer, view, &target);
    // The whole inventory once: ends what the client does with the item in the hand, the use button may still be down.
    setSlot(viewer, view.hand, ItemStack(getSlot(viewer, view.hand)));
}

// ---- the own death: the picture stays where it is, the HUD darkens it and says who it was (WatchHud) ----
void blackScreen(Player& viewer, View& view, float fadeIn, float hold, float fadeOut) {
    cameraFade(viewer, fadeIn, hold, fadeOut, 0, 0, 0);
    view.blackUntil = (double)now() + (fadeIn + hold + fadeOut) * 20;
    view.whiteUntil = 0; // took the place of it
}

// Still black when the teammate's view comes.
void turnBlack(Player& viewer, View& view, float fadeIn) { blackScreen(viewer, view, fadeIn, 0.15f, 0.4f); }

// False when it is over.
bool showDeath(Player& viewer, View& view) {
    if (!view.deadUntil) return false;
    if (now() >= view.deadUntil) {
        view.deadUntil = 0;
        return false;
    }
    if (!view.held) {
        hold(viewer, view);
        // Whoever fell is at the world spawn by now.
        if (math::distance(location(viewer), view.place) > JUMP) blackScreen(viewer, view, 0, 0.1f, 0.3f);
        teleport(viewer, view.place, rotation(viewer)); // also stops the body
    }
    if (int slot = selectedSlot(viewer); slot != view.hand) selectSlot(viewer, view.hand);
    showItems(viewer, view, nullptr);
    if (now() % REFRESH == 0) hideBody(viewer, true);
    if (view.deadUntil - now() == BLACK_TICKS) turnBlack(viewer, view, BLACK_TICKS / 20.0f);
    return true;
}

void skipDeath(Player& viewer, View& view) {
    auto left = view.deadUntil - now();
    if (left <= BLACK_TICKS || DEATH_TICKS - left < SKIP_AFTER) return;
    turnBlack(viewer, view, 0);
    view.deadUntil = now(); // the next tick goes on
}

// ---- every tick ----
void takeAlong(Player& viewer, View& view, Player const& target) {
    view.from = shownPose(view);
    view.to   = view.diedAt ? view.from : poseOf(target);
    if (math::distance(view.from.feet, view.to.feet) > JUMP) view.from = view.to;
    view.toMs = preciseClock::steadyMs();
    view.sent = view.from; // where the client is by now: the picture goes on from there
    teleport(viewer, view.from.feet, view.from.rot);
}

void copyState(Player& viewer, View& view, Player& target) {
    float health = currentHealth(target);
    if (health > 0 && health != currentHealth(viewer)) setHealth(viewer, health); // 0 would kill the viewer
    if (double until = FlashGlow::endsAt(target); until != view.flashSeen) {
        view.flashSeen = until;
        if (FlashGlow::showTo(viewer, target)) {
            view.whiteUntil = until;
            view.blackUntil = 0;
        } else if (view.whiteUntil > (double)now()) {
            FlashGlow::clearScreen(viewer);
            view.whiteUntil = 0;
        }
    }
    if (int slot = selectedSlot(target); slot != view.hand) selectHand(viewer, view, slot);
    showItems(viewer, view, &target);
    for (auto const* name : {prop::kShotSeq, prop::kInspectSeq, prop::kStateReload, prop::kCanUseItem, prop::kItemRaised})
        if (auto value = getProperty(target, name)) setChanged(viewer, name, *value);
    // Read by the resource pack (tools/rp/gen_gun_anim.py). 0: the player's own hand. Otherwise the player's own clicks do
    // not count, and 5-8 mean the same as 1-4: the change tells that these are the shots of somebody else.
    setChanged(viewer, prop::kView, 1 + (isUsingItem(target) ? 1 : 0) + (isSneaking(target) ? 2 : 0) + (view.other ? 4 : 0));
}

void step(Player& viewer, View& view, int direction) {
    if (auto* mate = neighbour(viewer, view.target, direction)) watch(viewer, view, *mate);
}

// Another slot than the teammate's: the mouse wheel, a number, a tap. The shorter way round tells the direction, so that the
// wheel goes on from the last slot to the first.
void turnWheel(Player& viewer, View& view) {
    int slot = selectedSlot(viewer);
    if (slot == view.hand) return;
    selectSlot(viewer, view.hand);
    if (!knowsHand(viewer, view)) return;
    view.handAt = now();
    step(viewer, view, (slot - view.hand + kHotbarSize) % kHotbarSize <= kHotbarSize / 2 ? 1 : -1);
}

void pressUse(Player& viewer, View& view) {
    bool again  = view.usedAt && now() - view.usedAt < USE_GAP;
    view.usedAt = now();
    if (again) return;
    if (view.deadUntil) skipDeath(viewer, view);
    else if (view.target) step(viewer, view, 1);
}

void update(Player& viewer, View& view) {
    if (!hasLivingBody(viewer)) return letGo(viewer, view); // still on the death screen
    if (showDeath(viewer, view)) return;

    if (view.diedAt && now() - view.diedAt > HOLD) view.diedAt = 0;
    auto* target = view.target ? findPlayer(*view.target) : nullptr;
    if (!target || !canWatch(viewer, *target)) {
        target = neighbour(viewer, view.target, 1);
        if (!target) return flyFreely(viewer, view);
        watch(viewer, view, *target);
    }
    turnWheel(viewer, view);
    target = findPlayer(*view.target);

    if (now() % REFRESH == 0) {
        hideBody(viewer, true);
        setBodyShown(viewer, *target, false);
    }
    copyState(viewer, view, *target);
    takeAlong(viewer, view, *target);
}

void updateAll() {
    for (auto it = gViews.begin(); it != gViews.end();) {
        auto* viewer = findPlayer(it->first);
        auto& view   = it->second;
        ++it; // stop() erases
        if (!viewer) continue; // playerLeave follows
        bool dead = PhaseManager::matchRunning() && !prop::isAlive(*viewer).value_or(false);
        if (dead && MemberManager::getPlayerTeam(*viewer) != TeamEnum::Spectator) {
            update(*viewer, view);
            continue;
        }
        if (dead) flyFreely(*viewer, view); // moved to the spectators by an admin
        stop(*viewer);
    }
}

void updateFine() {
    for (auto& [id, view] : gViews) {
        if (!view.target) continue;
        auto pose = shownPose(view);
        if (same(pose, view.sent)) continue;
        auto* viewer = findPlayer(id);
        if (!viewer) continue;
        view.sent = pose;
        movePlayerView(*viewer, pose.feet, pose.rot);
    }
}

bool isHeld(Player const& player) {
    auto it = gViews.find(idOf(player));
    return it != gViews.end() && it->second.held;
}
} // namespace

void init() {
    gSubs.add(events::tick(), updateAll);
    // Saved with the player, and nobody takes it back when the server crashes.
    gSubs.add(events::playerJoin(), [](Player& player) {
        prop::setNative(player, prop::kView, 0);
        if (gameModeOf(player) == GameMode::Adventure) setHovering(player, false);
    });
    gSubs.add(events::playerLeave(), stop);
    // The body is gone before the player counts as dead: do not follow it to the world spawn.
    gSubs.add(events::playerDie(), [](Player& dead, Actor*) {
        for (auto& [id, view] : gViews)
            if (view.target == idOf(dead)) view.diedAt = now();
    });
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        if (isHeld(ev.player)) ev.cancel = true;
    });
    gSubs.add(events::useButton(), [](Player& player) {
        if (auto it = gViews.find(idOf(player)); it != gViews.end() && it->second.held) pressUse(player, it->second);
    });
    events::setPlayerSwingHandler([](Player& player) { return isHeld(player); });
    Sound::setEars(watchedBy);
    gFineTask = preciseClock::scheduler().runInterval(updateFine, 1);
}

void shutdown() {
    gSubs.clear();
    events::setPlayerSwingHandler({});
    if (gFineTask != kNoTask) preciseClock::scheduler().clearRun(gFineTask);
    gFineTask = kNoTask;
    for (auto* player : allPlayers()) stop(*player); // now in adventure mode, like those who are alive
    Sound::setEars(nullptr);
    gViews.clear();
}

void start(Player& dead) {
    if (isActive(dead)) return;
    setGameMode(dead, GameMode::Spectator);
    if (!isSimulated(dead)) gViews[idOf(dead)].whiteUntil = FlashGlow::endsAt(dead); // bots have no picture
}

void die(Player& dead, Vec3 const& place) {
    if (isActive(dead)) return;
    if (isSimulated(dead) || place.y < VOID) return start(dead);
    auto& view      = gViews[idOf(dead)];
    view.place      = place;
    view.deadUntil  = now() + DEATH_TICKS;
    view.whiteUntil = FlashGlow::endsAt(dead); // blinded: stays so
    if (hasLivingBody(dead)) showDeath(dead, view);
    else setGameMode(dead, GameMode::Spectator);
}

void stop(Player& player) {
    auto it = gViews.find(idOf(player));
    if (it == gViews.end()) return;
    letGo(player, it->second);
    // Only here: on the way to the free flight it fades out as always.
    if (std::max(it->second.blackUntil, it->second.whiteUntil) > (double)now()) FlashGlow::clearScreen(player);
    gViews.erase(it);
}

bool isActive(Player const& player) { return gViews.contains(idOf(player)); }

Player* watchedBy(Player const& player) {
    auto it = gViews.find(idOf(player));
    return it != gViews.end() && it->second.target ? findPlayer(*it->second.target) : nullptr;
}

std::optional<int> deathAge(Player const& player) {
    auto it = gViews.find(idOf(player));
    if (it == gViews.end() || !it->second.deadUntil) return std::nullopt;
    return DEATH_TICKS - (int)(it->second.deadUntil - now());
}

} // namespace xbf::game::TeammateView
