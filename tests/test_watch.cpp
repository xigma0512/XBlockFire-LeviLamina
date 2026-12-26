#include "GameTest.h"

#include "xbf/api/PreciseClock.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Property.h"

#include <algorithm>

using namespace check;
using namespace xbf;
using namespace xbf::game;

// The dead who watch their teammates (TeammateView.h).

namespace {
using enum TeamEnum;

constexpr int HAND = 4, LIST = 8;

fake::Actor* watched(fake::Actor& player) {
    auto* mate = TeammateView::watchedBy(player);
    return mate ? &fake::of(*mate) : nullptr;
}

// Lethal damage and the "Respawn" button, up to the moment the death has been counted.
void kill(fake::Actor& player) {
    fake::hurt(player, nullptr, 1000);
    fake::ticks(2);
    fake::respawn(player);
    fake::ticks(5);
}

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
    CHECK(game.cid.subtitle.contains("正在觀看 Dee"));
    CHECK(typeOf(game.cid.inventory[HAND]) == typeOf(mainhandItem(game.dee)));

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

TEST("watching: the items switch the teammate") {
    Round game;
    auto& fay = game.defender("Fay"); // joined late: in the team, not in the round
    kill(game.cid);
    CHECK(sees(game.cid, game.dee));
    auto press = [&](int slot) {
        fake::select(game.cid, slot);
        fake::ticks(1);
        CHECK_EQ(game.cid.slot, HAND);
    };
    press(HAND + 1);
    CHECK(sees(game.cid, game.eve));
    CHECK(!hidden(game.dee, game.cid));
    press(HAND + 1);
    CHECK(sees(game.cid, game.dee));
    press(HAND - 1);
    CHECK(sees(game.cid, game.eve));
    press(HAND - 1);
    CHECK(sees(game.cid, game.dee));

    // The use button too (the client sends it only with something in the hand); held down it counts once.
    for (auto* mate : {&game.dee, &game.eve}) fake::select(*mate, 1);
    fake::ticks(1);
    for (int i = 0; i < 20; ++i) {
        fake::use(game.cid);
        fake::ticks(1);
    }
    CHECK(sees(game.cid, game.eve));
    CHECK(!game.cid.inUse);

    int  requested = 0;
    auto sub       = gameEvents::teammateListRequested().subscribe([&](Player& player) { requested += &fake::of(player) == &game.cid; });
    press(LIST);
    CHECK_EQ(requested, 1);
    gameEvents::teammateListRequested().unsubscribe(sub);
    CHECK_EQ(TeammateView::choices(game.cid).size(), 2u);
    TeammateView::choose(game.cid, game.dee.id);
    CHECK(sees(game.cid, game.dee));
    for (auto* no : {&game.ann, &fay, &game.cid}) {
        TeammateView::choose(game.cid, no->id); // an enemy, somebody who is not alive, oneself
        CHECK(sees(game.cid, game.dee));
    }
    TeammateView::choose(game.eve, game.dee.id); // alive
    CHECK(isFree(game.eve));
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
    CHECK(sees(game.dee, game.eve));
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
    fake::ticks(2 * SECOND);
    kill(dee);
    CHECK(fliesFreely(cid));
    CHECK(fliesFreely(dee));
    CHECK(cid.subtitle.contains("沒有存活的隊友"));
    fake::ticks(3 * SECOND); // Cid is back
    CHECK_EQ(cid.slot, 1);   // as before
    CHECK(MemberManager::isFighting(cid));
    CHECK(isFree(cid));
    CHECK(cid.mode == xbf::GameMode::Adventure);
    CHECK_EQ(fake::countItems(cid, ItemIds::Knife), 1);
    CHECK(prop::nativeBool(cid, prop::kCanUseItem) == true);
    CHECK(!cid.subtitle.contains("觀看"));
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
    CHECK(!fay.subtitle.contains("觀看"));
}

TEST("watching: the dead still on the death screen are taken along when they press the button") {
    Round game;
    fake::hurt(game.cid, nullptr, 1000);
    fake::ticks(1 * SECOND);
    CHECK(fliesFreely(game.cid));
    fake::respawn(game.cid);
    fake::ticks(1);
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
    CHECK_EQ(typeOf(game.cid.inventory[HAND]), "xblockfire:glock17");
    CHECK(!prop::itemUuid(game.cid.inventory[HAND])); // no gun behind it
    CHECK(lockModeOf(game.cid.inventory[HAND]) == ItemLockMode::LockInSlot);

    prop::setNative(game.dee, prop::kShotSeq, 7);
    prop::setNative(game.dee, prop::kStateReload, std::string("reloading"));
    fake::select(game.dee, 2);
    fake::ticks(1 * SECOND);
    fake::use(game.dee);
    fake::ticks(1);
    CHECK_EQ(typeOf(game.cid.inventory[HAND]), ItemIds::Knife);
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
    TeammateView::choose(game.cid, game.eve.id);
    fake::ticks(1);
    CHECK(group() != first);
    CHECK_EQ(prop::nativeInt(game.cid, prop::kShotSeq).value_or(0), 3);
    TeammateView::choose(game.cid, game.dee.id);

    setSlot(game.dee, 8, makeItem(ItemIds::Shop)); // would open the shop
    fake::select(game.dee, 8);
    fake::ticks(1);
    CHECK(isEmpty(game.cid.inventory[HAND]));
}

TEST("watching the C4 carrier: only one C4") {
    Round game;
    auto& carrier = findItem(game.ann, ItemIds::C4) ? game.ann : game.bob;
    auto& other   = &carrier == &game.ann ? game.bob : game.ann;
    kill(other);
    fake::select(carrier, 3);
    fake::ticks(1);
    CHECK(sees(other, carrier));
    CHECK_EQ(typeOf(other.inventory[HAND]), ItemIds::C4);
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
    TeammateView::choose(game.cid, game.eve.id);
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

TEST("watching: the ammunition and the reload of the teammate, also below the countdown") {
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
    CHECK(cid.actionBar.contains(std::to_string(gun->ammo) + "/∞"));
    CHECK(cid.actionBar.contains("重生倒數"));
    gun->ammo = 3;
    fake::ticks(3);
    CHECK(cid.actionBar.contains("3/∞"));

    fake::drop(dee); // reloads
    fake::ticks(5);
    CHECK(gunRuntimeState().isReloading(dee.id));
    CHECK(cid.actionBar.contains("||||") && !cid.actionBar.contains("∞"));
    fake::select(dee, 2); // the knife has none
    fake::ticks(5);
    CHECK(cid.actionBar.contains("重生倒數") && !cid.actionBar.contains("∞") && !cid.actionBar.contains("||||"));
    CHECK(!ann.actionBar.contains("重生倒數"));
}

TEST("watching: blinded with the teammate, not with the others") {
    Round game;
    kill(game.cid);
    game.eve.pos = Vec3{500, 86, 0};
    fake::world().walls = {AABB{Vec3{200, 0, -100}, Vec3{201, 200, 100}}};
    CHECK(!game.cid.white);
    game.dee.rot = {0, 0};
    CHECK(spawnEntity(0, "xblockfire:flashbang", math::add(game.dee.pos, Vec3{0, 1.6f, 3})) != nullptr);
    for (int i = 0; i < 3 * SECOND && !game.dee.white; ++i) fake::ticks(1);
    CHECK(game.dee.white.has_value());
    fake::ticks(1);
    CHECK(game.cid.white.has_value());
    CHECK(!game.eve.white);

    TeammateView::choose(game.cid, game.eve.id);
    fake::ticks(1);
    CHECK(!game.cid.white);
    TeammateView::choose(game.cid, game.dee.id); // what is left of it
    fake::ticks(1);
    CHECK(game.cid.white && (*game.cid.white)[0] + (*game.cid.white)[1] < (*game.dee.white)[0] + (*game.dee.white)[1]);

    // A second flash that is over sooner than the first one, but is seen all the same.
    game.cid.white.reset();
    game.dee.rot = {0, 100};
    CHECK(spawnEntity(0, "xblockfire:flashbang", math::add(game.dee.pos, Vec3{0, 1.6f, 3})) != nullptr);
    fake::ticks(2 * SECOND + 5);
    CHECK(game.dee.white == std::array<float, 2>{0.75f, 2.5f});
    CHECK(game.cid.white.has_value());

    // Not into the next life.
    kill(game.eve);
    kill(game.dee);
    CHECK(fliesFreely(game.cid));
    CHECK(!game.cid.white);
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
    TeammateView::choose(game.cid, game.eve.id);
    fake::ticks(1);
    CHECK(sees(game.cid, game.eve));
    shots = game.shoot();
    CHECK_EQ(times(game.cid, game.fire + ".3d"), shots);
    CHECK_EQ(times(game.cid, game.fire), 0);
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
    TeammateView::choose(game.cid, game.eve.id);
    CHECK(std::ranges::contains(game.cid.stoppedSounds, game.reload));
    CHECK(game.dee.stoppedSounds.empty());

    fake::ticks(5 * SECOND);
    TeammateView::choose(game.cid, game.dee.id);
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
