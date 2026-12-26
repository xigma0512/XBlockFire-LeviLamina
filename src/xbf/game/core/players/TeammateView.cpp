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
constexpr int HAND_SLOT = 4, LIST_SLOT = 8; // below the hand: the previous teammate, above: the next one

constexpr float  EYES     = 1.62f; // above the feet, standing: the client puts the camera there
constexpr float  JUMP     = 4.0f;  // blocks in one tick: a teleport, not a movement
constexpr double TICK_MS  = 50;
constexpr int    REFRESH  = 5;     // ticks: whoever comes into range gets the entities anew, in full size
constexpr int    HOLD     = 20;    // ticks, longer than the death takes (PlayerDeathHandler)
constexpr int    USE_GAP  = 6;     // ticks: a button that is held down is used again and again

struct Pose {
    Vec3 feet{0, 0, 0};
    Vec2 rot{0, 0};
};

struct View {
    std::optional<PlayerId> target; // empty: free flight
    Pose                    from, to; // the last tick
    double                  toMs = 0; // when `to` was taken
    Pose                    sent;
    std::string             item;       // in the hand
    double                  blindUntil = -1; // FlashGlow::endsAt() of the screen that is shown; -1: not known yet
    int                     ownSlot    = 0; // the selected one, before and after
    bool                    other      = false; // changes with every new teammate, see copyState()
    bool                    listOpen = false;
    std::uint64_t           diedAt   = 0; // the target, not yet handled
    std::uint64_t           usedAt   = 0;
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

ItemStack shownItem(std::string const& type, std::optional<std::string> const& name = std::nullopt) {
    auto item = makeItem(ItemSpec{.type = type, .nameTag = name, .lockMode = ItemLockMode::LockInSlot}); // cannot be dropped
    prop::markShownItem(item);
    return item;
}

void giveButtons(Player& viewer) {
    Hotbar hotbar;
    hotbar[HAND_SLOT - 1] = shownItem("minecraft:arrow", L::translate("watch.previous"));
    hotbar[HAND_SLOT + 1] = shownItem("minecraft:arrow", L::translate("watch.next"));
    hotbar[LIST_SLOT]     = shownItem("minecraft:name_tag", L::translate("watch.list"));
    sendHotbar(viewer, hotbar);
    selectSlot(viewer, HAND_SLOT);
}

// Out of the teammate's eyes, whatever comes next.
void detach(Player& viewer, View& view) {
    if (!view.target) return;
    Sound::leaveEars(viewer);
    showAgain(viewer, *view.target);
    view.target.reset();
    view.item.clear();
    ScopeSystem::watch(viewer, nullptr);
    removeItems(viewer, [](ItemStack const& item, int) { return prop::isShownItem(item); });
    selectSlot(viewer, view.ownSlot);
    if (view.blindUntil > 0) FlashGlow::clearScreen(viewer);
    view.blindUntil = -1;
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
    detach(viewer, view);
    if (gameModeOf(viewer) != GameMode::Spectator) setGameMode(viewer, GameMode::Spectator);
}

void watch(Player& viewer, View& view, Player& target) {
    if (view.target == idOf(target)) return;
    if (view.target) {
        Sound::leaveEars(viewer);
        showAgain(viewer, *view.target);
    } else {
        view.ownSlot = selectedSlot(viewer);
        hideBody(viewer, true); // before the spectator turns into somebody the others can see
        setGameMode(viewer, GameMode::Adventure);
        setInputPermission(viewer, "movement", false);
        setInputPermission(viewer, "camera", false);
        setHovering(viewer, true);
        giveButtons(viewer);
    }
    setBodyShown(viewer, target, false); // the camera is inside the head
    ScopeSystem::watch(viewer, &target);
    view.other = !view.other;
    view.target = idOf(target);
    view.diedAt = 0;
    view.from = view.to = poseOf(target);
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
    if (double until = FlashGlow::endsAt(target); until != view.blindUntil) {
        view.blindUntil = until;
        FlashGlow::showTo(viewer, target);
    }
    auto type = typeOf(mainhandItem(target));
    if (type == ItemIds::Shop || type == ItemIds::LobbyMenu || type == ItemIds::AdminMenu) type.clear(); // they open something
    if (type != view.item || typeOf(getSlot(viewer, HAND_SLOT)) != type) {
        view.item = type;
        setSlot(viewer, HAND_SLOT, type.empty() ? ItemStack{} : shownItem(type));
    }
    for (auto const* name : {prop::kShotSeq, prop::kInspectSeq, prop::kStateReload, prop::kCanUseItem, prop::kItemRaised})
        if (auto value = getProperty(target, name)) setChanged(viewer, name, *value);
    // Read by the resource pack (tools/rp/gen_gun_anim.py). 0: the player's own hand. Otherwise the player's own clicks do
    // not count, and 5-8 mean the same as 1-4: the change tells that these are the shots of somebody else.
    setChanged(viewer, prop::kView, 1 + (isUsingItem(target) ? 1 : 0) + (isSneaking(target) ? 2 : 0) + (view.other ? 4 : 0));
}

void pressButtons(Player& viewer, View& view) {
    int slot = selectedSlot(viewer);
    if (slot == HAND_SLOT) return;
    selectSlot(viewer, HAND_SLOT);
    if (slot == LIST_SLOT) {
        view.listOpen = true;
        gameEvents::teammateListRequested().emit(viewer);
    } else if (auto* mate = neighbour(viewer, view.target, slot < HAND_SLOT ? -1 : 1)) {
        watch(viewer, view, *mate);
    }
}

void update(Player& viewer, View& view) {
    if (!hasLivingBody(viewer)) return detach(viewer, view); // still on the death screen

    if (view.diedAt && now() - view.diedAt > HOLD) view.diedAt = 0;
    auto* target = view.target ? findPlayer(*view.target) : nullptr;
    if (!target || !canWatch(viewer, *target)) {
        target = neighbour(viewer, view.target, 1);
        if (!target) return flyFreely(viewer, view);
        watch(viewer, view, *target);
    }
    pressButtons(viewer, view);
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
        auto it = gViews.find(idOf(ev.player));
        if (it == gViews.end() || !it->second.target) return;
        ev.cancel   = true;
        auto& view  = it->second;
        bool  again = view.usedAt && now() - view.usedAt < USE_GAP;
        view.usedAt = now();
        if (again) return;
        if (auto* mate = neighbour(ev.player, view.target, 1)) watch(ev.player, view, *mate);
    });
    events::setPlayerSwingHandler([](Player& player) { return watchedBy(player) != nullptr; });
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
    if (!isSimulated(dead)) gViews.try_emplace(idOf(dead)); // bots have no picture
}

void stop(Player& player) {
    auto it = gViews.find(idOf(player));
    if (it == gViews.end()) return;
    detach(player, it->second);
    bool listOpen = it->second.listOpen;
    gViews.erase(it);
    if (listOpen) closeAllForms(player);
}

bool isActive(Player const& player) { return gViews.contains(idOf(player)); }

Player* watchedBy(Player const& player) {
    auto it = gViews.find(idOf(player));
    return it != gViews.end() && it->second.target ? findPlayer(*it->second.target) : nullptr;
}

std::vector<Player*> choices(Player const& player) {
    auto mates = allPlayers();
    std::erase_if(mates, [&](Player* mate) { return !canWatch(player, *mate); });
    return mates;
}

void choose(Player& player, PlayerId teammate) {
    auto  it   = gViews.find(idOf(player));
    auto* mate = findPlayer(teammate);
    if (it != gViews.end() && mate && hasLivingBody(player) && canWatch(player, *mate)) watch(player, it->second, *mate);
}

void listClosed(Player& player) {
    if (auto it = gViews.find(idOf(player)); it != gViews.end()) it->second.listOpen = false;
}

} // namespace xbf::game::TeammateView
