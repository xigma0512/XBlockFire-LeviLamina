#include "GameTest.h"

#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/phase/deathmatch/Gameover.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <cmath>

using namespace check;
using namespace xbf;
using namespace xbf::game;

// The dead who watch their teammates (TeammateView.h).

namespace {
using enum TeamEnum;

constexpr int DEATH = 40; // ticks: the place of the own death

fake::Actor* watched(fake::Actor& player) {
    auto* mate = TeammateView::watchedBy(player);
    return mate ? &fake::of(*mate) : nullptr;
}

// Lethal damage and the "Respawn" button, up to the moment the death has been counted.
void die(fake::Actor& player) {
    fake::hurt(player, nullptr, 1000);
    fake::ticks(2);
    fake::respawn(player);
    fake::ticks(5);
}

bool seesDeath(fake::Actor const& player) { return TeammateView::deathAge(const_cast<fake::Actor&>(player)).has_value(); }

// Until the place of the death is no longer shown.
void kill(fake::Actor& player) {
    die(player);
    for (int i = 0; i < DEATH && seesDeath(player); ++i) fake::ticks(1);
}

// With the use button, one teammate after the other.
void switchTo(fake::Actor& player, fake::Actor& mate) {
    for (int i = 0; i < 6 && watched(player) != &mate; ++i) {
        fake::ticks(7); // or it would count as held down
        fake::use(player);
    }
    CHECK(watched(player) == &mate);
}

// The teammate's white screen, drawn by the HUD (WatchHud): 0-32.
int whiteStep(fake::Actor const& player) {
    auto at = player.subtitle.find("§u§7§");
    if (at == std::string::npos) return 0;
    at += std::string("§u§7§").size();
    return std::stoi(player.subtitle.substr(at, 1), nullptr, 16) * 16
         + std::stoi(player.subtitle.substr(at + 1 + std::string("§").size(), 1), nullptr, 16) + 1;
}

ItemStack& hand(fake::Actor& player) { return player.inventory[player.slot]; }

int shownItems(fake::Actor& player) {
    return (int)std::ranges::count_if(player.inventory, [](auto const& item) { return !isEmpty(item) && prop::isShownItem(item); });
}

bool hidden(fake::Actor& seen, fake::Actor& viewer) { return viewer.hiddenBodies.contains(seen.id); }

bool allowed(fake::Actor& player, char const* permission) {
    auto it = player.permissions.find(permission);
    return it == player.permissions.end() || it->second;
}

// Nothing is left of the view.
bool isFree(fake::Actor& player) {
    bool small = std::ranges::any_of(allPlayers(), [&](Player* other) {
        // Others may still watch: small for everybody, and whom they watch is small for them.
        auto* theirs = TeammateView::watchedBy(*other);
        return (theirs != &player.player() && hidden(player, fake::of(*other)))
            || (!theirs && hidden(fake::of(*other), player));
    });
    return !watched(player) && !player.hovering && allowed(player, "movement") && allowed(player, "camera") && !small
        && shownItems(player) == 0 && prop::nativeInt(player, prop::kView).value_or(0) == 0
        && prop::nativeBool(player, prop::kItemRaised) != false;
}

bool fliesFreely(fake::Actor& player) { return isFree(player) && player.mode == xbf::GameMode::Spectator; }

bool sees(fake::Actor& player, fake::Actor& mate) {
    return watched(player) == &mate && player.mode == xbf::GameMode::Adventure && player.hovering && !allowed(player, "movement")
        && !allowed(player, "camera") && hidden(mate, player);
}

struct Round : Game {
    fake::Actor &ann = attacker("Ann"), &bob = attacker("Bob"), &cid = defender("Cid"), &dee = defender("Dee"), &eve = defender("Eve");
    Round() {
        start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        float x = 0;
        for (auto* player : {&ann, &bob, &cid, &dee, &eve}) player->pos = Vec3{x += 10, 86, 0};
    }
};
} // namespace

TEST("watching: the dead see a living teammate's view, and nobody sees them") {
    Round game;
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    CHECK(!MemberManager::isFighting(game.cid));
    for (auto* other : {&game.ann, &game.dee}) CHECK(hidden(game.cid, *other));
    CHECK(!hidden(game.eve, game.cid));
    CHECK_EQ(typeOf(hand(game.cid)), ItemIds::EmptyHand); // Dee has selected a slot without anything
    fake::ticks(2);
    CHECK(game.cid.subtitle.contains("正在觀戰") && game.cid.subtitle.contains("Dee"));

    // Along with the teammate: the body one tick behind, the picture smoothly in between.
    game.dee.pos = Vec3{40.5f, 87, 1};
    game.dee.rot = Vec2{10, 90};
    fake::ticks(1);
    CHECK(math::distance(game.cid.pos, Vec3{40, 86, 0}) < 0.01);
    fake::ticks(1);
    CHECK(math::distance(game.cid.pos, game.dee.pos) < 0.01);
    CHECK(math::distance(game.cid.viewPos, game.dee.pos) < 0.01);
    CHECK_EQ(game.cid.rot.y, 90.0f);
    game.dee.sneaking = true; // the eyes are lower
    fake::ticks(2);
    CHECK(math::distance(headLocation(game.cid), headLocation(game.dee)) < 0.01);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("watching: the server puts the body back when the client reports an old place") {
    Round game;
    kill(game.cid);
    for (int i = 0; i < 5; ++i) {
        game.cid.pos = Vec3{0, 200, 0};
        fake::ticks(1);
        CHECK(math::distance(game.cid.pos, game.dee.pos) < 0.01);
    }
}

TEST("watching: the picture moves on between the ticks") {
    Round game;
    kill(game.cid);
    std::vector<float> steps;
    auto task = preciseClock::scheduler().runInterval([&] { steps.push_back(game.cid.viewPos.x); }, 1);
    game.dee.pos.x += 1;
    fake::ticks(1);
    steps.clear();
    fake::ticks(1);
    preciseClock::scheduler().clearRun(task);
    CHECK_EQ(steps.size(), 5u);
    for (std::size_t i = 1; i < steps.size(); ++i) CHECK(steps[i] > steps[i - 1] && steps[i] - steps[i - 1] < 0.3f);
}

TEST("watching: the mouse wheel and the use button switch the teammate") {
    Round game;
    auto& fay = game.defender("Fay"); // joined late: in the team, not in the round
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    fake::select(game.dee, 1);
    fake::select(game.eve, 2);
    auto turn = [&](int notches) {
        fake::ticks(5); // the client has heard which slot is selected
        fake::select(game.cid, (game.cid.slot + notches + kHotbarSize) % kHotbarSize);
        fake::ticks(1);
        CHECK_EQ(game.cid.slot, watched(game.cid)->slot);
    };
    turn(1);
    CHECK(sees(game.cid, game.eve));
    CHECK(!hidden(game.dee, game.cid));
    turn(1);
    CHECK(sees(game.cid, game.dee));
    turn(-1);
    CHECK(sees(game.cid, game.eve));
    turn(-1);
    CHECK(sees(game.cid, game.dee));
    CHECK(!TeammateView::watchedBy(fay));

    // Three teammates tell the directions apart, also from the last slot to the first.
    MemberManager::setPlayerTeam(game.ann, Defender);
    std::vector<fake::Actor*> order{&game.ann, &game.dee, &game.eve};
    for (auto* mate : order) fake::select(*mate, 8);
    for (int next : {2, 0, 1}) {
        turn(1);
        CHECK(sees(game.cid, *order[(std::size_t)next]));
    }
    for (auto* mate : order) fake::select(*mate, 0);
    for (int next : {0, 2, 1}) {
        turn(-1);
        CHECK(sees(game.cid, *order[(std::size_t)next]));
    }

    // Held down it counts once.
    fake::ticks(10);
    for (int i = 0; i < 20; ++i) {
        fake::use(game.cid);
        fake::ticks(1);
    }
    CHECK(sees(game.cid, game.eve));
    CHECK(!game.cid.inUse);
}

TEST("watching: the use button works with every item, with none, and on blocks and players") {
    Round game;
    kill(game.cid);
    setSlot(game.eve, 5, makeItem("xblockfire:flashbang_item"));
    setSlot(game.eve, 8, makeItem(ItemIds::Shop));
    for (int slot : {0, 1, 2, 3, 4, 5, 8}) { // nothing, the pistol, the knife, the defuser, nothing, a grenade, the shop
        for (auto press : {fake::use, fake::useOn}) {
            switchTo(game.cid, game.dee);
            fake::select(game.eve, slot);
            switchTo(game.cid, game.eve);
            fake::ticks(7);
            CHECK_EQ(game.cid.slot, slot);
            press(game.cid);
            CHECK(sees(game.cid, game.dee));
        }
    }
}

TEST("watching: a teammate who changes the weapon does not press the buttons of the viewer") {
    Round game;
    kill(game.cid);
    fake::select(game.dee, 2);
    fake::ticks(1);
    CHECK_EQ(game.cid.slot, 2);
    fake::select(game.cid, 1); // the client reports only now what it was told before
    fake::ticks(1);
    CHECK(sees(game.cid, game.dee));
    CHECK_EQ(game.cid.slot, 2);
}

TEST("watching: the next teammate when the watched one dies, leaves or changes the team") {
    Round game;
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    // The picture stays until the death counts. It does not follow the body to the world spawn.
    Vec3 at = game.cid.pos;
    fake::hurt(game.dee, nullptr, 1000);
    fake::ticks(3);
    CHECK(math::distance(game.cid.pos, at) < 0.01);
    fake::respawn(game.dee);
    game.dee.pos = Vec3{500, 86, 500};
    for (int i = 0; i < 4; ++i) {
        fake::ticks();
        CHECK(math::distance(game.cid.pos, Vec3{500, 86, 500}) > 100);
    }
    CHECK(sees(game.cid, game.eve));
    CHECK(seesDeath(game.dee));
    CHECK(math::distance(game.cid.pos, game.eve.pos) < 0.01);

    // Moved by an admin, the dead watch their new team; alive, the team changes with the next life.
    TeamSelection::apply(game.cid, Attacker, true);
    fake::ticks(2);
    CHECK(sees(game.cid, game.ann));
    fake::leave(game.ann);
    fake::ticks(2);
    CHECK(sees(game.cid, game.bob));
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("watching: free flight without a living teammate, and back when there is one again") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 25 * SECOND));
    fake::select(cid, 1);
    kill(cid);
    CHECK(sees(cid, dee));
    fake::ticks(5);
    kill(dee);
    fake::ticks(1);
    CHECK(fliesFreely(cid));
    CHECK(fliesFreely(dee));
    CHECK(cid.subtitle.contains("沒有存活的隊友"));
    fake::ticks(1 * SECOND); // Cid is back
    CHECK_EQ(cid.slot, 1);   // as before
    CHECK(MemberManager::isFighting(cid));
    CHECK(isFree(cid));
    CHECK(cid.mode == xbf::GameMode::Adventure);
    CHECK_EQ(fake::countItems(cid, ItemIds::Knife), 1);
    CHECK(prop::nativeBool(cid, prop::kCanUseItem) == true);
    CHECK(!cid.subtitle.contains("觀戰"));
    CHECK(sees(dee, cid));
    fake::ticks(3 * SECOND);
    CHECK(MemberManager::isFighting(dee) && isFree(dee) && dee.mode == xbf::GameMode::Adventure);
    kill(ann);
    CHECK(fliesFreely(ann));
}

TEST("watching ends with the round, the match, an admin's order and the plugin") {
    using End = void (*)(Round&);
    struct Case {
        End  end;
        bool fightsAgain;
    };
    Case const cases[] = {
        {[](Round& g) { // the round
             kill(g.dee);
             kill(g.eve);
             CHECK(runUntil("bombplant.buying", 15 * SECOND));
         }, true},
        {[](Round& g) { g.stop(false); fake::ticks(10); }, false},
        {[](Round& g) { g.stop(true); CHECK(runUntil("bombplant.action", 30 * SECOND)); }, true},
        {[](Round& g) { // the match: a whole team leaves
             fake::leave(g.ann);
             fake::leave(g.bob);
             CHECK(runUntil("bombplant.gameover", 2 * SECOND));
             CHECK(sees(g.cid, g.dee));
             CHECK(runUntil("bombplant.idle", 40 * SECOND));
         }, false},
        {[](Round&) { fake::disable(); }, false},
    };
    for (auto const& [end, fightsAgain] : cases) {
        Round game;
        kill(game.cid);
        CHECK(sees(game.cid, game.dee));
        end(game);
        CHECK(isFree(game.cid));
        CHECK(!TeammateView::isActive(game.cid));
        CHECK(game.cid.mode == xbf::GameMode::Adventure);
        CHECK_EQ(MemberManager::isFighting(game.cid), fightsAgain);
        CHECK_EQ(fake::countItems(game.cid, ItemIds::Knife), fightsAgain ? 1 : 0);
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("watching: moved to the spectators, and leaving and coming back") {
    Round game;
    kill(game.cid);
    TeamSelection::apply(game.cid, Spectator, true);
    fake::ticks(2);
    CHECK(fliesFreely(game.cid));
    CHECK(!TeammateView::isActive(game.cid));

    kill(game.dee);
    CHECK(sees(game.dee, game.eve));
    fake::leave(game.dee);
    CHECK(isFree(game.dee)); // what is saved with the player
    fake::ticks(5);
    auto& again = fake::join("Dee");
    fake::ticks(2);
    CHECK(sees(again, game.eve)); // no way to look around freely

    // Whoever chose to watch flies freely, as before.
    auto& fay = fake::join("Fay");
    fake::ticks(5);
    CHECK(fliesFreely(fay));
    CHECK(!TeammateView::isActive(fay));
    CHECK(!fay.subtitle.contains("觀戰"));
}

TEST("watching: the dead still on the death screen are taken along when they press the button") {
    Round game;
    fake::hurt(game.cid, nullptr, 1000);
    fake::ticks(1 * SECOND);
    CHECK(fliesFreely(game.cid));
    fake::respawn(game.cid);
    fake::ticks(1);
    CHECK(seesDeath(game.cid) && game.cid.mode == xbf::GameMode::Adventure); // what is left of the two seconds
    fake::ticks(DEATH);
    CHECK(sees(game.cid, game.dee));
    game.cid.deathScreen = true;
    game.cid.health      = 0;
    fake::ticks(1);
    CHECK(!watched(game.cid) && shownItems(game.cid) == 0);
    fake::respawn(game.cid);
    fake::ticks(2);
    CHECK(sees(game.cid, game.dee));
}

TEST("watching: the teammate's inspect is seen, and the own left click does nothing") {
    Round game;
    auto  looks = [](fake::Actor& player) { return prop::nativeInt(player, prop::kInspectSeq).value_or(0); };
    kill(game.cid);
    fake::select(game.dee, 1);
    fake::ticks(3 * SECOND); // everything is raised
    CHECK(sees(game.cid, game.dee));
    int before = looks(game.dee);
    fake::leftClick(game.dee);
    fake::ticks(2);
    CHECK_EQ(looks(game.dee), (before + 1) % 4);
    CHECK_EQ(looks(game.cid), looks(game.dee));

    fake::ticks(1 * SECOND);
    fake::leftClick(game.cid);
    CHECK(!fake::attack(game.cid, game.ann));
    fake::ticks(2);
    CHECK_EQ(looks(game.cid), looks(game.dee));
    CHECK_EQ(looks(game.dee), (before + 1) % 4);
}

TEST("watching: the hand shows what the teammate holds and does") {
    Round game;
    kill(game.cid);
    fake::select(game.dee, 1);
    fake::ticks(1);
    CHECK_EQ(typeOf(hand(game.cid)), "xblockfire:glock17");
    CHECK(!prop::itemUuid(hand(game.cid))); // no gun behind it
    CHECK(!ActorManager::getActor(hand(game.cid)));
    CHECK(lockModeOf(hand(game.cid)) == ItemLockMode::LockInSlot);

    prop::setNative(game.dee, prop::kShotSeq, 7);
    prop::setNative(game.dee, prop::kStateReload, std::string("reloading"));
    fake::select(game.dee, 2);
    fake::ticks(1 * SECOND);
    fake::use(game.dee);
    fake::ticks(1);
    CHECK_EQ(typeOf(hand(game.cid)), ItemIds::Knife);
    CHECK_EQ(prop::nativeInt(game.dee, prop::kShotSeq).value_or(0), 9); // the first swing: the next odd number
    CHECK_EQ(prop::nativeInt(game.cid, prop::kShotSeq).value_or(0), 9);
    CHECK(prop::nativeString(game.cid, prop::kStateReload) == "reloading");
    CHECK_EQ(prop::nativeInt(game.cid, prop::kView).value_or(0) % 4, 2);
    game.dee.sneaking = true;
    fake::ticks(1);
    CHECK_EQ(prop::nativeInt(game.cid, prop::kView).value_or(0) % 4, 0);
    game.dee.sneaking = false;
    fake::release(game.dee);
    fake::ticks(1);
    CHECK_EQ(prop::nativeInt(game.cid, prop::kView).value_or(0) % 4, 1);
    // Another number of shots is no shot when somebody else is watched: the pack has to know.
    auto group = [&] { return (prop::nativeInt(game.cid, prop::kView).value_or(0) - 1) / 4; };
    int  first = group();
    prop::setNative(game.eve, prop::kShotSeq, 3);
    switchTo(game.cid, game.eve);
    fake::ticks(1);
    CHECK(group() != first);
    CHECK_EQ(prop::nativeInt(game.cid, prop::kShotSeq).value_or(0), 3);
    switchTo(game.cid, game.dee);

    setSlot(game.dee, 8, makeItem(ItemIds::Shop)); // would open the shop
    fake::select(game.dee, 8);
    fake::ticks(1);
    CHECK_EQ(typeOf(hand(game.cid)), ItemIds::EmptyHand);
}

TEST("watching: the hotbar is a picture of the teammate's, and only changes are sent") {
    Round game;
    setSlot(game.dee, 4, makeItem("xblockfire:flashbang_item", 2));
    setSlot(game.dee, 8, makeItem(ItemIds::Shop));
    fake::select(game.dee, 2);
    kill(game.cid);
    auto alike = [&](fake::Actor& mate) {
        for (int slot = 0; slot < kHotbarSize; ++slot) {
            auto const &own = game.cid.inventory[slot], &theirs = mate.inventory[slot];
            auto type = typeOf(theirs) == ItemIds::Shop ? "" : typeOf(theirs);
            if (type.empty() && slot == mate.slot) type = ItemIds::EmptyHand;
            CHECK_EQ(typeOf(own), type);
            if (type.empty()) continue;
            CHECK(prop::isShownItem(own) && !prop::itemUuid(own) && lockModeOf(own) == ItemLockMode::LockInSlot);
            if (!isEmpty(theirs)) CHECK_EQ(amountOf(own), amountOf(theirs));
        }
        CHECK_EQ(game.cid.slot, mate.slot);
    };
    alike(game.dee);

    int sent = game.cid.inventoriesSent;
    fake::ticks(2 * SECOND);
    CHECK_EQ(game.cid.inventoriesSent, sent);
    CHECK(!LoadoutManager::setPrimaryFree(game.dee, "ak47"));
    clearSlot(game.dee, 4);
    fake::select(game.dee, 0);
    fake::ticks(1);
    alike(game.dee);
    fake::select(game.dee, 7); // nothing there
    fake::ticks(1);
    alike(game.dee);
    fake::select(game.dee, 0);
    fake::ticks(1);
    alike(game.dee);
    CHECK_EQ(game.cid.inventoriesSent, sent);
    switchTo(game.cid, game.eve);
    alike(game.eve);
    CHECK_EQ(fake::countItems(game.dee, "xblockfire:ak47"), 1);
}

TEST("death: the place of it stays on the screen for two seconds, with who it was, then a teammate's view") {
    Round game;
    game.cid.rot = Vec2{5, 120};
    shootDown(game.ann, game.cid); // and half a second
    Vec3        at  = game.cid.pos;
    int         age = 0;
    std::string dark; // turns black step by step
    for (; seesDeath(game.cid) && age < 100; ++age) {
        CHECK(!watched(game.cid) && game.cid.mode == xbf::GameMode::Adventure && !allowed(game.cid, "camera"));
        CHECK(math::distance(game.cid.pos, at) < 0.01); // nothing tells where the enemy is
        CHECK_EQ(game.cid.rot.y, 120.0f);
        CHECK(hidden(game.cid, game.ann) && hidden(game.cid, game.dee));
        CHECK(game.cid.subtitle.contains("Ann") && !game.cid.subtitle.contains("觀戰"));
        CHECK(!MemberManager::isFighting(game.cid));
        auto step = game.cid.subtitle.substr(game.cid.subtitle.find("§u§4§"), std::string("§u§4§0").size());
        CHECK(step >= dark);
        dark = step;
        fake::ticks(1);
    }
    CHECK_EQ(dark, std::string("§u§4§f"));
    CHECK(age > 25 && age <= DEATH);
    CHECK(sees(game.cid, game.dee));
    fake::ticks(5);
    CHECK(game.cid.subtitle.contains("正在觀戰") && !game.cid.subtitle.contains("Ann"));
    CHECK_EQ(game.cid.fades.size(), 1u); // to black and back
    CHECK(!game.cid.fades[0].white);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("death: somebody who fell sees the place where it was, not the world spawn") {
    Round game;
    Vec3  at = game.cid.pos;
    die(game.cid);
    CHECK(seesDeath(game.cid));
    CHECK(math::distance(game.cid.pos, at) < 0.01);
    fake::ticks(2);
    CHECK(game.cid.subtitle.contains("意外"));

    game.dee.pos.y = -100; // out of the world: there is nothing to see
    die(game.dee);
    CHECK(!seesDeath(game.dee));
    fake::ticks(1);
    CHECK(sees(game.dee, game.eve));
}

TEST("death: the use button skips the rest, but not for whoever died while shooting") {
    Round game;
    die(game.cid);
    for (int i = 0; i < 16; ++i) { // the button is still down
        fake::use(game.cid);
        fake::ticks(1);
    }
    CHECK(seesDeath(game.cid));
    fake::ticks(7);
    fake::use(game.cid);
    fake::ticks(1);
    CHECK(sees(game.cid, game.dee)); // and has not gone on to the next one
    fake::use(game.cid);
    CHECK(sees(game.cid, game.dee));

    // the first moment does not count
    die(game.dee);
    fake::use(game.dee);
    fake::ticks(1);
    CHECK(seesDeath(game.dee));
}

TEST("death: nothing of it is left when the next life begins earlier") {
    for (int left : {1, 3, 20, 39}) {
        Round game;
        die(game.cid);
        fake::ticks(DEATH - 5 - left);
        TeammateView::stop(game.cid);
        CHECK(isFree(game.cid));
        CHECK(!TeammateView::isActive(game.cid) && !seesDeath(game.cid));
    }
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 25 * SECOND));
    die(cid);
    CHECK(seesDeath(cid));
    game.stop(false);
    fake::ticks(10);
    CHECK(isFree(cid) && cid.mode == xbf::GameMode::Adventure);
    CHECK(isFree(ann));
}

TEST("death: no gap in the picture while the phase changes") {
    auto gaps = [](fake::Actor& player) {
        int count = 0;
        for (; seesDeath(player); fake::ticks(1)) count += !player.subtitle.contains("§u§4§");
        return count;
    };
    {
        Round game;
        for (auto* player : {&game.dee, &game.eve}) kill(*player);
        die(game.cid); // the last one: the round is decided
        CHECK_EQ(gaps(game.cid), 0);
    }
    Game  game;
    auto& cid = game.defender("Cid");
    game.attacker("Ann");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 25 * SECOND));
    die(cid);
    fake::ticks(2);
    CHECK(cid.subtitle.contains(" 秒後重生"));
    PhaseManager::updatePhase(std::make_unique<DeathmatchGameOverPhase>());
    fake::ticks(4);
    CHECK(seesDeath(cid) && !cid.subtitle.contains("重生")); // nobody comes back any more
    CHECK_EQ(gaps(cid), 0);
}

TEST("death: the crosshair, the scope and the marks go along with the death and the view") {
    auto crosshair = [](fake::Actor& player) { return player.subtitle.contains("§q§0§r"); };
    auto killMark  = [](fake::Actor& player) { return player.subtitle.contains("§m§1§"); };
    Round game;
    CHECK(crosshair(game.cid));
    die(game.cid);
    fake::ticks(2);
    for (; seesDeath(game.cid); fake::ticks(1)) CHECK(!crosshair(game.cid)); // it would be on the black screen
    fake::ticks(2);
    CHECK(sees(game.cid, game.dee) && crosshair(game.cid) && game.cid.subtitle.contains("正在觀戰"));

    // The marks of the teammate, together with the bar.
    DamageSystem::applyPlayerDamage(game.dee, game.bob, 1000, "ak47");
    fake::ticks(2);
    CHECK(killMark(game.cid) && crosshair(game.cid) && game.cid.subtitle.contains("正在觀戰"));
    fake::ticks(1 * SECOND);
    CHECK(!killMark(game.cid));

    // The sniper rifle of the teammate: none at the hip, the overlay with its own while aiming.
    CHECK(!LoadoutManager::setPrimaryFree(game.dee, "ssg08"));
    fake::select(game.dee, 0);
    fake::ticks(3 * SECOND);
    CHECK(!crosshair(game.cid));
    fake::use(game.dee);
    fake::ticks(4);
    CHECK(!crosshair(game.cid) && game.cid.subtitle.contains("§s§c§o§p§e§r") && game.cid.subtitle.contains("正在觀戰"));

    kill(game.dee);
    kill(game.eve); // nobody is left
    fake::ticks(2);
    CHECK(fliesFreely(game.cid) && crosshair(game.cid) && !game.cid.subtitle.contains("§s§c§o§p§e§r"));
    CHECK(runUntil("bombplant.buying", 15 * SECOND));
    fake::ticks(3);
    // the notice of the buying phase, in the same box, and nothing of the dead
    CHECK(crosshair(game.cid) && !game.cid.subtitle.contains("§u§1") && !game.cid.subtitle.contains("§u§4"));
    CHECK(game.cid.subtitle.contains("§u§a§r") && game.cid.subtitle.contains("開啟商店"));
}

TEST("death: the body stays hidden from whoever loads it again") {
    Round game;
    die(game.cid);
    CHECK(hidden(game.cid, game.ann));
    game.ann.hiddenBodies.clear(); // back from the world spawn, it is a new entity for the client
    fake::ticks(5);
    CHECK(seesDeath(game.cid) && hidden(game.cid, game.ann));
}

TEST("death: the next life does not begin in the dark") {
    Round game;
    die(game.cid);
    for (int i = 0; i < DEATH && (game.cid.fades.empty() || game.cid.fades.back().in == 0); ++i) fake::ticks(1);
    CHECK(game.cid.fades.back().in > 0); // turns black
    auto black = game.cid.fades.back();
    CHECK(black.in + black.hold + black.out < 1);
    auto count = game.cid.fades.size();
    TeammateView::stop(game.cid); // comes back right now
    fake::ticks(5);
    CHECK_EQ(game.cid.fades.size(), count); // another one would only make it longer

    kill(game.dee);
    kill(game.eve); // Cid is gone from the views, but does not fight: free flight
    CHECK(fliesFreely(game.eve));
    CHECK(game.eve.fades.back().in > 0);
}

TEST("death: no black screen in the last moment of the own white one") {
    int until = 0; // ticks from now until the picture of a death turns black
    {
        Round game;
        die(game.dee);
        until = 7 - *TeammateView::deathAge(game.dee) + DEATH - 6;
    }
    for (int left : {until - 1, until}) { // the client's one lasts 2 ticks longer: the fade-in
        Round game;
        FlashGlow::start(game.dee, 1, left / 20.0 - 1);
        die(game.dee);
        fake::ticks(DEATH);
        CHECK(sees(game.dee, game.eve) || sees(game.dee, game.cid));
        CHECK_EQ(game.dee.fades.size(), 1u); // merged with the white one, it would be full white again
    }
}

TEST("death: out of the world while blinded, and before the body is back") {
    Round game;
    FlashGlow::start(game.dee, 1.5, 0.5);
    game.dee.pos.y = -100;
    die(game.dee);
    fake::ticks(2);
    CHECK(sees(game.dee, game.eve) || sees(game.dee, game.cid));
    CHECK_EQ(whiteStep(game.dee), 0);
    CHECK_EQ(game.dee.fades.size(), 1u); // the own white screen ends as it would have

    game.eve.pos.y = -100;
    fake::hurt(game.eve, nullptr, 1000);
    for (int i = 0; i < 20; ++i) { // the client takes its time
        fake::ticks(1);
        CHECK(!game.eve.subtitle.contains("自由視角"));
    }
    fake::respawn(game.eve);
    fake::ticks(3);
    CHECK(sees(game.eve, game.cid) && game.eve.subtitle.contains("Cid"));
}

TEST("death: the body stays hidden from whoever was watching") {
    for (int offset = 0; offset < 5; ++offset) { // hidden anew every fifth tick
        Round game;
        kill(game.cid);
        CHECK(sees(game.cid, game.dee));
        fake::ticks(offset);
        for (auto* watchedOne : {&game.dee, &game.eve}) { // the second time nobody is left to watch
            fake::hurt(*watchedOne, nullptr, 1000);
            fake::ticks(2);
            fake::respawn(*watchedOne);
            for (int i = 0; i < 15; ++i) {
                fake::ticks();
                if (watchedOne->hovering) CHECK(hidden(*watchedOne, game.cid)); // the body is held at the place of the death
            }
            CHECK(watchedOne->hovering && watched(game.cid) != watchedOne);
        }
        CHECK(!watched(game.cid));
    }
}

TEST("death: moved to the spectators, leaving, and the whole team dead during it") {
    Round game;
    die(game.cid);
    TeamSelection::apply(game.cid, Spectator, true);
    fake::ticks(2);
    CHECK(fliesFreely(game.cid) && !TeammateView::isActive(game.cid));
    die(game.dee);
    fake::leave(game.dee);
    CHECK(isFree(game.dee));
    kill(game.eve);
    CHECK(fliesFreely(game.eve));
    fake::ticks(2);
    CHECK(game.eve.subtitle.contains("自由視角"));
}

TEST("watching the C4 carrier: only one C4") {
    Round game;
    auto& carrier = findItem(game.ann, ItemIds::C4) ? game.ann : game.bob;
    auto& other   = &carrier == &game.ann ? game.bob : game.ann;
    kill(other);
    fake::select(carrier, 3);
    fake::ticks(1);
    CHECK(sees(other, carrier));
    CHECK_EQ(typeOf(hand(other)), ItemIds::C4);
    other.actionBar.clear();
    fake::use(other);
    fake::ticks(2);
    CHECK(!other.actionBar.contains("C4"));
    fake::leave(other);
    fake::ticks(5);
    CHECK(C4Manager::entity() == nullptr);
    CHECK_EQ(fake::countItems(carrier, ItemIds::C4), 1);
}

TEST("watching: not in the way of anybody, and not hurt") {
    Round game;
    kill(game.cid);
    fake::ticks(2);
    game.dee.velocity = game.cid.velocity = Vec3{0, 0, 0};
    fake::ticks(3);
    CHECK_EQ(game.dee.velocity.x, 0.0f);
    CHECK_EQ(game.cid.velocity.x, 0.0f);

    // Vanilla damage: does not count as another death.
    int  deaths = 0;
    auto sub    = gameEvents::deathCounted().subscribe([&](DeathCountedEvent const&) { ++deaths; });
    fake::ticks(2 * SECOND);
    kill(game.cid);
    fake::ticks(5);
    gameEvents::deathCounted().unsubscribe(sub);
    CHECK_EQ(deaths, 0);
    CHECK(sees(game.cid, game.dee));

    // Neither fire nor an explosion, which do hurt the teammate at the same place; and no fist.
    CHECK(!fake::attack(game.cid, game.ann));
    CHECK(fake::attack(game.dee, game.ann));
    game.dee.health = game.dee.maxHealth;
    CHECK(spawnEntity(0, "xblockfire:fragmentation", game.dee.pos) != nullptr);
    fake::ticks(3 * SECOND);
    CHECK(game.dee.health < game.dee.maxHealth);
    CHECK_EQ(game.cid.health, game.dee.health); // the teammate's
    game.dee.health = game.dee.maxHealth;
    auto* fire      = spawnEntity(0, "xblockfire:incendiary_grenade", game.dee.pos);
    fake::hitBlock(*fire, BlockHit{BlockPos{}, BlockFace::Up, game.dee.pos});
    fake::ticks(1 * SECOND);
    CHECK(game.dee.health < game.dee.maxHealth);
    CHECK_EQ(game.cid.health, game.dee.health); // the teammate's
    CHECK(sees(game.cid, game.dee));
}

TEST("watching: the health is the teammate's, and full again afterwards") {
    Round game;
    game.dee.health = 7;
    kill(game.cid);
    CHECK_EQ(game.cid.health, 7.0f);
    game.dee.health = 3;
    fake::ticks(1);
    CHECK_EQ(game.cid.health, 3.0f);
    switchTo(game.cid, game.eve);
    fake::ticks(1);
    CHECK_EQ(game.cid.health, game.eve.health);

    // Dying at 0 does not take the viewer along.
    fake::hurt(game.eve, nullptr, 1000);
    fake::ticks(3);
    CHECK(game.cid.health > 0 && hasLivingBody(game.cid));
    fake::ticks(5);
    CHECK(sees(game.cid, game.dee));
    CHECK_EQ(game.cid.health, 3.0f);
    kill(game.dee); // the last one
    CHECK(runUntil("bombplant.buying", 15 * SECOND));
    CHECK_EQ(game.cid.health, game.cid.maxHealth);
}

TEST("watching: the ammunition and the reload of the teammate, alone in the action bar") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 25 * SECOND));
    fake::select(dee, 1);
    fake::ticks(4 * SECOND);
    kill(cid);
    CHECK(sees(cid, dee));
    fake::ticks(3);
    auto gun = ActorManager::getActor(dee.inventory[1]);
    CHECK(gun != nullptr);
    CHECK(cid.actionBar.contains(std::to_string(gun->ammo) + "/∞") && !cid.actionBar.contains("\n"));
    CHECK(cid.subtitle.contains("Dee") && cid.subtitle.contains(" 秒後重生") && !cid.subtitle.contains("\n"));
    gun->ammo = 3;
    fake::ticks(3);
    CHECK(cid.actionBar.contains("3/∞"));

    fake::drop(dee); // reloads
    fake::ticks(5);
    CHECK(gunRuntimeState().isReloading(dee.id));
    CHECK(cid.actionBar.contains("||||") && !cid.actionBar.contains("∞"));
    fake::select(dee, 2); // the knife has none
    fake::ticks(5);
    CHECK(!cid.actionBar.contains("∞") && !cid.actionBar.contains("||||"));
    CHECK(cid.subtitle.contains(" 秒後重生") && !ann.subtitle.contains("重生"));
}

TEST("watching: one line in the action bar, whatever the teammate or the player's own body has to say") {
    Game  game;
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.attacker("Ann");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 25 * SECOND));
    fake::select(dee, 1);
    fake::ticks(4 * SECOND);
    kill(cid);
    CHECK(sees(cid, dee));
    InvincibilitySystem::setInvincible(dee, 100); // has just come back
    InvincibilitySystem::setInvincible(cid, 100);
    fake::ticks(3);
    CHECK(dee.actionBar.contains("無敵時間"));
    CHECK(cid.actionBar.contains("/∞") && !cid.actionBar.contains("\n"));
    fake::select(dee, 2);
    fake::ticks(3);
    CHECK(!cid.actionBar.contains("無敵時間"));
}

TEST("death: the countdown to the respawn is there from the first moment, in free flight, and ends with the wait") {
    Game  game;
    auto& cid = game.defender("Cid");
    game.attacker("Ann");
    auto& eve = game.attacker("Eve");
    auto  waits = [](fake::Actor& player) { return player.subtitle.contains(" 秒後重生"); };
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 25 * SECOND));
    die(cid);
    fake::ticks(2);
    CHECK(seesDeath(cid) && waits(cid) && cid.subtitle.contains("5 秒後重生"));
    fake::ticks(DEATH + 3);
    CHECK(fliesFreely(cid) && waits(cid)); // the only defender
    for (int i = 0; i < 5 * SECOND && !MemberManager::isFighting(cid); ++i) fake::ticks(1);
    CHECK(MemberManager::isFighting(cid));
    fake::ticks(3);
    CHECK(!waits(cid));

    die(eve);
    fake::ticks(DEATH + 3);
    CHECK(waits(eve));
    TeamSelection::apply(eve, TeamEnum::Spectator, true);
    fake::ticks(4);
    CHECK(!waits(eve));

    die(cid);
    fake::ticks(DEATH + 3);
    CHECK(waits(cid));
    game.stop(false);
    fake::ticks(4);
    CHECK(!waits(cid));
}

TEST("death: no countdown in bomb plant") {
    Round game;
    die(game.cid);
    fake::ticks(2);
    CHECK(seesDeath(game.cid) && !game.cid.subtitle.contains("重生"));
    fake::ticks(DEATH + 3);
    CHECK(sees(game.cid, game.dee) && !game.cid.subtitle.contains("重生"));
}

TEST("watching: blinded with the teammate, not with the others") {
    Round game;
    kill(game.cid);
    game.eve.pos = Vec3{500, 86, 0};
    fake::world().walls = {AABB{Vec3{200, 0, -100}, Vec3{201, 200, 100}}};
    auto fades = game.cid.fades.size();
    CHECK_EQ(whiteStep(game.cid), 0);
    game.dee.rot = {0, 0};
    CHECK(spawnEntity(0, "xblockfire:flashbang", math::add(game.dee.pos, Vec3{0, 1.6f, 3})) != nullptr);
    for (int i = 0; i < 3 * SECOND && !game.dee.white; ++i) fake::ticks(1);
    CHECK(game.dee.white.has_value());
    fake::ticks(1);
    CHECK_EQ(whiteStep(game.cid), 32);

    // Gone at once with the next teammate, by the wheel too, and back with what is left: 1.8 seconds, then 4.5 to fade.
    switchTo(game.cid, game.eve);
    fake::ticks(1);
    CHECK_EQ(whiteStep(game.cid), 0);
    fake::ticks(3 * SECOND);
    fake::select(game.cid, (game.cid.slot + 1) % 9);
    fake::ticks(1);
    CHECK(watched(game.cid) == &game.dee);
    int left = whiteStep(game.cid);
    CHECK(left > 16 && left < 26);
    fake::ticks(2 * SECOND);
    CHECK(whiteStep(game.cid) > 0 && whiteStep(game.cid) < 12); // less than half of it is shown as well
    fake::ticks(2 * SECOND);
    CHECK_EQ(whiteStep(game.cid), 0);

    // A second, weaker flash does not end the first one sooner.
    for (float turn : {0.0f, 100.0f}) {
        game.dee.rot = {0, turn};
        CHECK(spawnEntity(0, "xblockfire:flashbang", math::add(game.dee.pos, Vec3{0, 1.6f, 3})) != nullptr);
        fake::ticks(2 * SECOND + 5);
    }
    CHECK(game.dee.white && (*game.dee.white)[0] > 0.7f && (*game.dee.white)[0] < 0.75f);
    CHECK_EQ(whiteStep(game.cid), (int)std::ceil(32 * FlashGlow::whiteness(game.dee)));

    // The next one takes over by itself.
    FlashGlow::start(game.dee, 5, 1);
    fake::ticks(1);
    CHECK_EQ(whiteStep(game.cid), 32);
    die(game.dee);
    fake::ticks(2 * SECOND);
    CHECK(sees(game.cid, game.eve));
    CHECK_EQ(whiteStep(game.cid), 0);
    FlashGlow::start(game.eve, 5, 1);
    fake::ticks(1);
    CHECK_EQ(whiteStep(game.cid), 32);

    // Not into the next life.
    kill(game.eve);
    CHECK(fliesFreely(game.cid));
    CHECK_EQ(whiteStep(game.cid), 0);
    CHECK_EQ(game.cid.fades.size(), fades); // a camera fade could not be taken back
}

TEST("death: the own white screen ends as it would have, and does not fill again") {
    for (bool early : {false, true}) {
        Round game;
        game.cid.rot = {0, 0};
        CHECK(spawnEntity(0, "xblockfire:flashbang", math::add(game.cid.pos, Vec3{0, 1.6f, 3})) != nullptr);
        for (int i = 0; i < 3 * SECOND && !game.cid.white; ++i) fake::ticks(1);
        CHECK(game.cid.white.has_value());
        auto count = game.cid.fades.size();
        auto ends  = game.cid.fadeEnds;
        shootDown(game.ann, game.cid);
        fake::ticks(5);
        CHECK(seesDeath(game.cid) && game.cid.white);
        if (early) TeammateView::stop(game.cid);
        else fake::ticks(DEATH);
        CHECK(early || sees(game.cid, game.dee));
        CHECK_EQ(game.cid.fades.size(), count);
        CHECK_EQ(game.cid.fadeEnds, ends);
        fake::ticks(5 * SECOND);
        CHECK(!game.cid.white);
    }
}

TEST("watching: through the scope, also the AWP's; it ends with the view") {
    for (auto gun : {"ssg08", "awp"}) {
        Round game;
        bool  scoped = false;
        auto  sub    = gameEvents::scopeChanged().subscribe([&](Player& player, bool on) {
            if (&fake::of(player) == &game.cid) scoped = on;
        });
        CHECK(!LoadoutManager::setPrimaryFree(game.dee, gun));
        fake::select(game.dee, 0);
        fake::ticks(3 * SECOND);
        kill(game.cid);
        CHECK(sees(game.cid, game.dee));
        CHECK(!scoped);
        fake::use(game.dee);
        fake::ticks(2);
        CHECK(scoped);
        CHECK(game.cid.fov == 30.0f);

        // The body dies: a command reaches the player only after the respawn.
        fake::release(game.dee);
        fake::ticks(3 * SECOND);
        CHECK(!scoped && !game.cid.fov);
        fake::use(game.dee);
        fake::ticks(2);
        CHECK(scoped && game.cid.fov);
        fake::hurt(game.cid, nullptr, 1000);
        fake::ticks(2);
        CHECK(!scoped);
        fake::release(game.dee);
        fake::ticks(1);
        fake::respawn(game.cid);
        fake::ticks(3);
        CHECK(!game.cid.fov);
        gameEvents::scopeChanged().unsubscribe(sub);
    }
}

TEST("watching: who gets a team during the match does not fly around; bots stay spectators") {
    Round game;
    auto& fay = fake::join("Fay");
    fake::ticks(5);
    CHECK(fliesFreely(fay));
    TeamSelection::apply(fay, Defender, false);
    fake::ticks(2);
    CHECK(watched(fay) && fay.mode == xbf::GameMode::Adventure);

    game.eve.simulated = true;
    kill(game.eve);
    CHECK(fliesFreely(game.eve));
    CHECK(!TeammateView::isActive(game.eve));
}

// ---- sounds: 2D for whose ears they are, 3D (".3d", much louder close by) for everybody else ----
namespace {
int times(fake::Actor const& player, std::string const& sound) { return (int)std::ranges::count(player.sounds, sound); }

struct Shots : Round {
    std::string fire = "xblockfire.fire.ak47", reload = "xblockfire.reload.ak47";
    Shots() {
        CHECK(!LoadoutManager::setPrimaryFree(dee, "ak47"));
        fake::select(dee, 1);
        fake::ticks(1);
        fake::select(dee, 0);
        fake::ticks(2 * SECOND);
    }
    void clear() {
        for (auto* player : fake::ofType("minecraft:player")) player->sounds.clear(), player->stoppedSounds.clear();
    }
    int shoot() {
        auto& gun    = *ActorManager::getActor(dee.inventory[0]);
        int   before = gun.ammo;
        clear();
        fake::use(dee);
        fake::ticks(SECOND / 2);
        fake::release(dee);
        fake::ticks(2);
        CHECK(before - gun.ammo > 2);
        return before - gun.ammo;
    }
};
} // namespace

TEST("watching: the shots sound as they do to the teammate, the first one too, which his own client plays") {
    Shots game;
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    int shots = game.shoot();
    CHECK_EQ(times(game.dee, game.fire), shots - 1);
    CHECK_EQ(times(game.cid, game.fire), shots);
    CHECK_EQ(times(game.cid, game.fire + ".3d"), 0);
    // in the fight nothing changes, however near
    game.eve.pos = game.dee.pos;
    shots        = game.shoot();
    for (auto* other : {&game.ann, &game.eve}) {
        CHECK_EQ(times(*other, game.fire + ".3d"), shots);
        CHECK_EQ(times(*other, game.fire), 0);
    }
    CHECK_EQ(times(game.dee, game.fire + ".3d"), 0);

    // through the eyes of somebody else: like to them
    switchTo(game.cid, game.eve);
    fake::ticks(1);
    CHECK(sees(game.cid, game.eve));
    shots = game.shoot();
    CHECK_EQ(times(game.cid, game.fire + ".3d"), shots);
    CHECK_EQ(times(game.cid, game.fire), 0);
}

TEST("watching: the kick of the gun comes with the shot, once, but not from a teammate whose number is not there yet") {
    Shots game;
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    game.dee.toldNow.clear();
    game.cid.toldNow.clear();
    int shots = game.shoot();
    CHECK_EQ((int)game.dee.toldNow.size(), shots);
    CHECK_EQ((int)game.cid.toldNow.size(), shots);
    for (std::size_t i = 0; i < std::min(game.dee.toldNow.size(), game.cid.toldNow.size()); ++i) {
        CHECK_EQ(game.cid.toldNow[i].value, game.dee.toldNow[i].value);
        CHECK_EQ(game.cid.toldNow[i].ms, game.dee.toldNow[i].ms);
    }
    for (auto* other : {&game.ann, &game.eve}) CHECK(other->toldNow.empty());

    // The number of the next one is another: the client gets it together with player:view, or it would count as a shot.
    switchTo(game.cid, game.eve);
    fake::ticks(1);
    CHECK(sees(game.cid, game.eve));
    game.cid.toldNow.clear();
    game.shoot();
    CHECK(game.cid.toldNow.empty()); // the shots of somebody else
    CHECK(prop::nativeInt(game.cid, prop::kShotSeq) != prop::nativeInt(game.dee, prop::kShotSeq));
    switchTo(game.cid, game.dee);
    auto toldBefore = game.dee.toldNow.size();
    fake::click(game.dee); // before the tick
    CHECK_EQ(game.dee.toldNow.size(), toldBefore + 1);
    CHECK(game.cid.toldNow.empty());
    fake::ticks(2);
    CHECK(sees(game.cid, game.dee));
    CHECK(prop::nativeInt(game.cid, prop::kShotSeq) == prop::nativeInt(game.dee, prop::kShotSeq));

    // a sniper rifle: with the tick, like the end of the scope
    game.cid.toldNow.clear();
    int before = prop::nativeInt(game.dee, prop::kShotSeq).value_or(0);
    CHECK(!LoadoutManager::setPrimaryFree(game.dee, "awp"));
    fake::ticks(2 * SECOND);
    toldBefore = game.dee.toldNow.size(); // the raise was told at once
    fake::click(game.dee);
    CHECK_EQ(prop::nativeInt(game.dee, prop::kShotSeq).value_or(-1), (before + 1) % 16);
    fake::ticks(2);
    CHECK_EQ(game.dee.toldNow.size(), toldBefore);
    CHECK(game.cid.toldNow.empty());
    CHECK(prop::nativeInt(game.cid, prop::kShotSeq) == prop::nativeInt(game.dee, prop::kShotSeq));
}

TEST("watching: the camera shakes with every shot of the teammate, as it does to him") {
    Shots game;
    auto& fay = fake::join("Fay"); // flies around next to the shooter
    MemberManager::chooseTeam(fay, Spectator);
    fay.mode = xbf::GameMode::Spectator;
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    fay.pos = game.dee.pos;
    int own = game.dee.shakes, watcher = game.cid.shakes, mate = game.eve.shakes, flying = fay.shakes, enemy = game.ann.shakes;
    int shots = game.shoot();
    CHECK_EQ(game.dee.shakes - own, shots);
    CHECK_EQ(game.cid.shakes - watcher, shots);
    CHECK_EQ(game.cid.shake, game.dee.shake);
    CHECK_EQ(game.eve.shakes, mate);
    CHECK_EQ(fay.shakes, flying);
    CHECK_EQ(game.ann.shakes, enemy);
}

TEST("watching: the raise of the teammate's gun is seen, also that of another one of the same kind") {
    Shots game;
    auto  seq = [](fake::Actor& player) { return prop::nativeInt(player, prop::kRaiseSeq).value_or(0); };
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    CHECK_EQ(seq(game.cid), seq(game.dee));
    int before = seq(game.dee);
    CHECK(!LoadoutManager::setPrimaryFree(game.dee, "ak47"));
    fake::ticks(2);
    CHECK(seq(game.dee) != before);
    CHECK_EQ(seq(game.cid), seq(game.dee));
}

TEST("watching: what only the teammate hears: raising, reloading, hits, the empty gun") {
    Shots game;
    kill(game.cid);
    game.shoot();
    game.clear();
    fake::drop(game.dee);
    fake::ticks(2);
    for (auto* player : {&game.dee, &game.cid}) CHECK(times(*player, game.reload) == 1 && !times(*player, game.reload + ".3d"));
    CHECK(times(game.eve, game.reload + ".3d") == 1 && !times(game.eve, game.reload));

    // broken off: for both
    fake::select(game.dee, 1);
    fake::ticks(1);
    auto stopped = [&](fake::Actor const& player) { return std::ranges::count(player.stoppedSounds, game.reload); };
    CHECK_EQ(stopped(game.dee), 1);
    CHECK_EQ(stopped(game.cid), 1);
    CHECK_EQ(stopped(game.eve), 0);

    game.clear();
    fake::select(game.dee, 0);
    fake::ticks(2 * SECOND);
    for (auto* player : {&game.dee, &game.cid}) CHECK_EQ(times(*player, "xblockfire.raise.ak47"), 1);
    CHECK_EQ(times(game.eve, "xblockfire.raise.ak47"), 0);

    ActorManager::getActor(game.dee.inventory[0])->ammo = 0;
    fake::click(game.dee);
    fake::ticks(2);
    for (auto* player : {&game.dee, &game.cid}) CHECK_EQ(times(*player, "xblockfire.empty_gun"), 1);

    game.clear();
    shootDown(game.dee, game.ann);
    CHECK(!MemberManager::isFighting(game.ann));
    CHECK(times(game.dee, "xblockfire.kill") + times(game.dee, "xblockfire.kill_headshot") == 1);
    for (auto const& sound : game.dee.sounds) CHECK_EQ(times(game.cid, sound), times(game.dee, sound));
    CHECK_EQ(times(game.eve, "xblockfire.kill") + times(game.eve, "xblockfire.kill_headshot"), 0);
}

TEST("watching: a long sound does not go on in the ears after a change of the view") {
    Shots game;
    kill(game.cid);
    game.shoot();
    auto reload = [&] {
        ActorManager::getActor(game.dee.inventory[0])->ammo = 1;
        game.clear();
        fake::drop(game.dee);
        fake::ticks(2);
        CHECK_EQ(times(game.cid, game.reload), 1);
        CHECK(!std::ranges::contains(game.cid.stoppedSounds, game.reload));
    };
    reload();
    switchTo(game.cid, game.eve);
    CHECK(std::ranges::contains(game.cid.stoppedSounds, game.reload));
    CHECK(game.dee.stoppedSounds.empty());

    fake::ticks(5 * SECOND);
    switchTo(game.cid, game.dee);
    fake::ticks(1);
    reload();
    TeammateView::stop(game.cid);
    CHECK(std::ranges::contains(game.cid.stoppedSounds, game.reload));
}

TEST("free flight: at the head of the shooter the shots are no louder than to the shooter, further off like to all") {
    Shots game;
    auto& fay = fake::join("Fay");
    fake::ticks(5);
    CHECK(fliesFreely(fay));
    for (auto [distance, inside] : {std::pair{0.0f, true}, {3.0f, true}, {12.0f, false}}) {
        fay.pos   = math::add(game.dee.pos, Vec3{0, 0, distance});
        int shots = game.shoot();
        CHECK_EQ(times(fay, game.fire), inside ? shots : 0);
        CHECK_EQ(times(fay, game.fire + ".3d"), inside ? 0 : shots);
    }
}
