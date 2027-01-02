// Two rooms do not touch each other. The players are put side by side, which the copies of the maps never do: so it is the
// rooms that keep them apart, not the distance.

#include "GameTest.h"
#include "Flight.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Math.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/RoomControl.h"
#include "xbf/game/core/players/PlayerEntry.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>
#include <cmath>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

bool read(fake::Actor& player, std::string const& text) {
    return std::ranges::any_of(player.messages, [&](std::string const& message) { return message.contains(text); });
}

bool heardAny(fake::Actor& player, std::string const& part) {
    return std::ranges::any_of(player.sounds, [&](std::string const& sound) { return sound.contains(part); });
}

// A match in each of two rooms, a player of each team in each, all fighting.
struct TwoMatches : Game {
    fake::Actor& ann = attacker("Ann");
    fake::Actor& cid = defender("Cid");
    fake::Actor& bob = attacker("Bob");
    fake::Actor& dee = defender("Dee");

    TwoMatches() {
        Room* second = RoomControl::open(GameModeEnum::BombPlant, 0);
        fake::ticks(10);
        PlayerEntry::move(bob.player(), *second);
        PlayerEntry::move(dee.player(), *second);
        start();
        second->phases().updatePhase(second->activeMode().createForceStartPhase());
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(2 * SECOND);
        CHECK(MemberManager::isFighting(bob));
        // The two copies of the spawns, brought together.
        ann.pos = Vec3{100, 86, 100};
        cid.pos = Vec3{100, 86, 130};
        bob.pos = Vec3{130, 86, 100};
        dee.pos = Vec3{130, 86, 130};
        fake::ticks(SECOND);
        for (auto* player : {&ann, &cid, &bob, &dee}) {
            player->messages.clear();
            player->sounds.clear();
            player->particles.clear();
            player->velocity = Vec3{0, 0, 0};
        }
    }

    void shoot(fake::Actor& shooter, fake::Actor& at, int shots = 4, float height = 1.55f) {
        fake::select(shooter, 1);
        fake::ticks(1 * SECOND);
        for (int i = 0; i < shots; ++i) {
            fake::aimAt(shooter, math::add(at.pos, Vec3{0, height, 0}));
            fake::click(shooter);
            fake::ticks(SECOND / 2);
        }
    }
};

// Lets go of a grenade as a client does, and the behavior pack spawns it.
fake::Actor& throwGrenade(fake::Actor& thrower, std::string const& id) {
    auto slot = findItem(thrower, "xblockfire:" + id + "_item");
    CHECK(slot.has_value());
    fake::select(thrower, slot.value_or(0));
    fake::ticks(SECOND);
    fake::use(thrower);
    fake::ticks(5);
    fake::release(thrower);
    fake::ticks(3);
    auto& grenade = fake::of(*spawnEntity(0, "xblockfire:" + id, headLocation(thrower)));
    fake::ticks(2);
    return grenade;
}

void land(fake::Actor& grenade, Vec3 const& on) {
    BlockPos block{(int)std::floor(on.x), (int)on.y - 1, (int)std::floor(on.z)};
    fake::hitBlock(grenade, BlockHit{block, BlockFace::Up, on});
}

bool hasPrimary(fake::Actor& player) { return !isEmpty(player.inventory[0]); }

} // namespace

TEST("isolation: a bullet goes through who is in another room") {
    TwoMatches game;
    game.ann.sneaking = true;
    game.dee.pos      = math::add(game.ann.pos, Vec3{0, 0, 2});
    game.cid.pos      = math::add(game.ann.pos, Vec3{0, 0, 6}); // behind
    float full        = game.dee.health;
    game.shoot(game.ann, game.dee, 1, 1.1f); // at the body: the line goes on to the one behind
    CHECK_EQ(game.dee.health, full);
    CHECK(game.cid.health < full);
}

TEST("isolation: shots, hits and their effects are not heard or seen in another room") {
    TwoMatches game;
    game.ann.sneaking = true;
    game.dee.pos      = math::add(game.ann.pos, Vec3{1, 0, 0});
    game.cid.pos      = math::add(game.ann.pos, Vec3{0, 0, 3});
    game.shoot(game.ann, game.cid);
    CHECK(heardAny(game.cid, "xblockfire.fire."));
    CHECK(!game.cid.particles.empty());
    CHECK(!heardAny(game.dee, "xblockfire."));
    CHECK_EQ(game.dee.particles.size(), 0u);
    CHECK_EQ(game.dee.shakes, 0);
}

TEST("isolation: the knife does not reach into another room") {
    TwoMatches game;
    game.dee.pos = math::add(game.ann.pos, Vec3{0, 0, 1.5f});
    float full   = game.dee.health;
    fake::select(game.ann, 2);
    fake::ticks(SECOND);
    fake::aimAt(game.ann, math::add(game.dee.pos, Vec3{0, 1.2f, 0}));
    fake::leftClick(game.ann);
    fake::click(game.ann);
    fake::ticks(SECOND);
    CHECK_EQ(game.dee.health, full);
    CHECK(!heardAny(game.dee, "xblockfire."));
    CHECK_EQ(game.dee.particles.size(), 0u);
}

TEST("isolation: no push between rooms") {
    TwoMatches game;
    game.dee.pos = math::add(game.ann.pos, Vec3{0.3f, 0, 0});
    fake::ticks();
    CHECK_EQ(game.ann.velocity.x, 0.0f);
    CHECK_EQ(game.dee.velocity.x, 0.0f);
}

TEST("isolation: chat, announcements and match sounds stay in the room") {
    TwoMatches game;
    fake::chat(game.ann, "hello");
    CHECK(read(game.cid, "hello"));
    CHECK(!read(game.bob, "hello"));
    CHECK(!read(game.dee, "hello"));

    CHECK(RoomCommand::forcestop(Rooms::get(1)).success);
    CHECK(read(game.bob, L::translate("command.force_stopped")));
    CHECK(!read(game.ann, L::translate("command.force_stopped")));
    fake::ticks(10 * SECOND);
    CHECK(RoomCommand::settingMap(Rooms::get(1), 2).success);
    CHECK(read(game.dee, "Dust II"));
    CHECK(!read(game.cid, "Dust II"));

    game.ann.sounds.clear();
    game.ann.messages.clear();
    CHECK(RoomCommand::forcestart(Rooms::get(1)).success);
    fake::ticks(20 * SECOND);
    CHECK(!read(game.ann, "Dust II"));
}

TEST("isolation: a team change is told to the room only") {
    TwoMatches game;
    auto& eve = fake::join("Eve");
    TeamSelection::apply(eve, TeamEnum::Attacker, false);
    CHECK(read(game.ann, L::translate("command.join_team", "Eve", L::translate("team.Attacker"))));
    CHECK(!read(game.bob, L::translate("command.join_team", "Eve", L::translate("team.Attacker"))));
}

TEST("isolation: name tags, team x-ray and watching are within the room") {
    TwoMatches game;
    auto& eve = fake::join("Eve"); // watches room 1
    fake::ticks(SECOND);
    CHECK(game.ann.variants.contains(idOf(game.cid.player())) == false); // enemies never
    CHECK_EQ(fake::xrayMark(game.ann, game.bob), 0);                     // same team, other room
    CHECK_EQ(fake::xrayMark(eve, game.bob), 0);
    CHECK(fake::xrayMark(eve, game.ann) != 0);
    CHECK(!game.ann.variants.contains(idOf(game.bob.player())));
    CHECK(!eve.variants.contains(idOf(game.bob.player())));
    CHECK(eve.variants.contains(idOf(game.ann.player())));

    // The only teammate of the dead is in the other room: nobody to watch.
    fake::hurt(game.ann, nullptr, 1000);
    fake::ticks(5 * SECOND);
    CHECK(math::distance(game.ann.pos, game.bob.pos) > 5);
}

TEST("isolation: grenades and fire hurt, blind and are heard in their room only") {
    TwoMatches game;
    // Cid of the room of the thrower and Dee of the other one stand at the same place.
    Vec3 const place = math::add(game.ann.pos, Vec3{0, 0, 10});
    game.cid.pos = game.dee.pos = place;
    for (auto const* id : {"fragmentation", "incendiary_grenade"}) {
        LoadoutManager::addThrowable(game.ann, id);
        game.cid.health = game.cid.maxHealth; // the first one does not kill, the second one does
        float cid = game.cid.health, dee = game.dee.health;
        auto& grenade = throwGrenade(game.ann, id);
        grenade.pos   = place;
        if (std::string(id) == "incendiary_grenade") land(grenade, place);
        fake::ticks(4 * SECOND);
        CHECK(game.cid.health < cid);
        CHECK_EQ(game.dee.health, dee);
    }
    LoadoutManager::addThrowable(game.ann, "flashbang");
    throwGrenade(game.ann, "flashbang").pos = math::add(place, Vec3{0, 1, 0});
    fake::ticks(4 * SECOND);
    CHECK(heardAny(game.cid, "xblockfire.flash_explode"));
    CHECK(!heardAny(game.dee, "xblockfire."));
    CHECK_EQ(game.dee.particles.size(), 0u);
}

TEST("isolation: kills are told to, and counted for, their own room only") {
    TwoMatches game;
    game.cid.pos = math::add(game.ann.pos, Vec3{0, 0, 2});
    shootDown(game.ann, game.cid);
    CHECK(!MemberManager::isFighting(game.cid));
    fake::ticks(2 * SECOND);
    CHECK(game.ann.bossBar.contains("Cid"));
    CHECK(!game.bob.bossBar.contains("Cid"));
    CHECK(!game.dee.bossBar.contains("Cid"));
    CHECK(!read(game.bob, "Cid"));
    CHECK(!read(game.dee, "Cid"));
    CHECK_EQ(gameroom().stats().get("Ann").kills, 1);
    CHECK_EQ(Rooms::get(1).stats().get("Ann").kills, 0); // the second room
    CHECK_EQ(Rooms::get(1).stats().get("Cid").deaths, 0);
}

// The results page itself is nothing but client and not in the tests: it lists room.players() with room.stats().
TEST("isolation: the end of a match is the business of its room only") {
    TwoMatches game;
    int const last = gameroom().rules().bombPlant.winningScore - 1;
    setVariable("attacker_score", last);
    game.cid.pos = math::add(game.ann.pos, Vec3{0, 0, 2});
    shootDown(game.ann, game.cid);
    CHECK(runUntil("bombplant.gameover", 10 * SECOND));
    fake::ticks(2 * SECOND);
    CHECK(heardAny(game.ann, "xblockfire.match_win"));
    CHECK(heardAny(game.cid, "xblockfire.match_lose"));
    for (auto* other : {&game.bob, &game.dee}) {
        CHECK(!heardAny(*other, "xblockfire.match_"));
        CHECK(!heardAny(*other, "xblockfire.round_"));
    }
    CHECK_EQ(std::string(Rooms::get(1).phases().getPhase().phaseId()), std::string("bombplant.action"));
    CHECK_EQ((int)Rooms::get(1).variables().number("attacker_score", 0), 0);
}

TEST("isolation: the side bar tells of the own room") {
    Game  game;
    auto& ann    = game.attacker("Ann");
    auto& bob    = game.attacker("Bob");
    Room* second = RoomControl::open(GameModeEnum::BombPlant, 2);
    fake::ticks(10);
    PlayerEntry::move(bob.player(), *second);
    fake::ticks(3 * SECOND);
    auto shows = [](fake::Actor& player, std::string const& text) {
        return std::ranges::any_of(player.sidebar, [&](std::string const& line) { return line.contains(text); });
    };
    CHECK(shows(ann, "Melon Map"));
    CHECK(!shows(ann, "Dust II"));
    CHECK(shows(bob, "Dust II"));
    CHECK(!shows(bob, "Melon Map"));
}

TEST("isolation: a gun on the ground is picked up in its room only") {
    TwoMatches game;
    CHECK(!LoadoutManager::setPrimaryFree(game.cid, "ak47"));
    fake::hurt(game.cid, nullptr, 1000);
    fake::ticks(6);
    auto guns = fake::ofType("xblockfire:dropped_gun");
    CHECK_EQ(guns.size(), 1u);
    if (guns.empty()) return;
    Vec3 const place = math::add(game.ann.pos, Vec3{40, 0, 0});
    guns[0]->pos     = place;
    fake::ticks(2 * SECOND);
    guns[0]->pos = game.dee.pos = place;
    fake::ticks(SECOND);
    CHECK(!hasPrimary(game.dee));
    CHECK_EQ(fake::ofType("xblockfire:dropped_gun").size(), 1u);
    game.ann.pos = place;
    fake::ticks(SECOND);
    CHECK(hasPrimary(game.ann));
}
