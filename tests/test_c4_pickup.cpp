// The C4 on the ground: who gets it by walking into it, and who does not.

#include "GameTest.h"

#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "xbf/api/Math.h"

#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr int KNIFE = 2;

bool hasC4(fake::Actor& player) { return fake::countItems(player, ItemIds::C4) > 0; }
bool isDropped() { return !fake::ofType(EntityIds::DroppedC4).empty(); }

int c4Count() {
    int count = (int)fake::ofType(EntityIds::DroppedC4).size();
    for (auto* player : fake::ofType("minecraft:player")) count += fake::countItems(*player, ItemIds::C4);
    return count;
}

// How often this player has been told that this one has picked it up.
int told(fake::Actor& listener, fake::Actor& taker) {
    return (int)std::ranges::count_if(listener.messages, [text = L::translate("c4.pickup.broadcast", taker.name)](auto const& message) {
        return message.contains(text);
    });
}

// A round in which Ann has just thrown the C4 away with Q. Everybody else is far from it and from each other.
struct Thrown {
    Game         game;
    fake::Actor& ann = game.attacker("Ann");
    fake::Actor& cid = game.defender("Cid");
    Vec3         spot;
    fake::Actor *bob = nullptr, *eve = nullptr, *bot = nullptr;

    explicit Thrown(int mates = 0, bool withBot = false) {
        if (mates > 0) bob = &game.attacker("Bob");
        if (mates > 1) eve = &game.attacker("Eve");
        if (withBot) BotManager::add(TeamEnum::Attacker), bot = fake::ofType("minecraft:player").back();
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        for (auto* mate : {bob, eve})
            if (mate && hasC4(*mate)) std::swap(mate->inventory[C4], ann.inventory[C4]);
        CHECK(hasC4(ann));
        spot    = ann.pos;
        cid.pos = away(20);
        if (bob) bob->pos = away(30);
        if (eve) eve->pos = away(40);
        if (bot) bot->pos = away(50);
        throwIt();
    }
    Vec3 away(float x, float y = 0, float z = 0) const { return math::add(spot, Vec3{x, y, z}); }
    void throwIt() {
        fake::select(ann, C4);
        fake::drop(ann);
        fake::ticks();
        CHECK(isDropped());
        fake::select(ann, KNIFE);
        lie(spot);
    }
    // Nothing flies by itself here.
    void lie(Vec3 const& at) {
        for (auto* c4 : fake::ofType(EntityIds::DroppedC4)) c4->pos = at;
    }
    static constexpr int C4 = 3;
};

} // namespace

TEST("c4 pickup: a teammate gets it by touching it, not from beside it, above it or below it") {
    Thrown round(1);
    auto&  bob = *round.bob;
    // Boxes: 0.6 x 1.8 for the player, 0.5 x 0.5 for the C4.
    for (Vec3 const& at : {round.away(0.6f), round.away(-0.6f), round.away(0, 0, 0.6f), round.away(0, 0.6f), round.away(0, 3), round.away(0, -2), round.away(0, -4)}) {
        bob.pos = at;
        fake::ticks(5);
        CHECK(!hasC4(bob));
    }
    bob.pos = round.away(0.5f);
    fake::ticks();
    CHECK(hasC4(bob));
    CHECK(!isDropped());
    CHECK_EQ(typeOf(bob.inventory[Thrown::C4]), ItemIds::C4);
    CHECK_EQ(told(round.ann, bob), 1);
    CHECK_EQ(told(bob, bob), 1);
    CHECK_EQ(told(round.cid, bob), 0);
    fake::ticks(1 * SECOND);
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(told(bob, bob), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4 pickup: not through a thin wall or floor") {
    Thrown round(1);
    auto&  bob = *round.bob;
    // Both as near as the wall lets them, a trapdoor is 3/16 thick.
    fake::world().walls = {AABB{round.away(0.25f, 0, -2), round.away(0.4375f, 3, 2)}};
    bob.pos             = round.away(0.4375f + 0.3f);
    fake::ticks(5);
    CHECK(!hasC4(bob));
    fake::world().walls = {AABB{round.away(-2, 0.5f, -2), round.away(2, 0.6875f, 2)}};
    bob.pos             = round.away(0, 0.6875f);
    fake::ticks(5);
    CHECK(!hasC4(bob));
    fake::world().walls = {AABB{round.away(-2, -0.1875f, -2), round.away(2, 0, 2)}};
    bob.pos             = round.away(0, -0.1875f - 1.8f);
    fake::ticks(5);
    CHECK(!hasC4(bob));
    CHECK(isDropped());
}

TEST("c4 pickup: who has thrown it gets it by touch only after having been clear of it") {
    Thrown round;
    auto&  ann = round.ann;
    fake::ticks(2 * SECOND); // straight down, or against a wall
    CHECK(!hasC4(ann));
    for (int i = 1; i <= 20; ++i) { // runs after it
        ann.pos = round.away(i * 0.28f);
        round.lie(round.away(i * 0.28f + 0.5f));
        fake::ticks();
        CHECK(!hasC4(ann));
    }
    round.lie(round.spot);
    ann.pos = round.away(0.7f); // a moment beside it is not enough
    fake::ticks(5);
    ann.pos = round.spot;
    fake::ticks(5);
    CHECK(!hasC4(ann));
    round.lie(round.away(0, 3)); // straight up: over the head, and down again
    fake::ticks(5);
    round.lie(round.spot);
    fake::ticks(5);
    CHECK(!hasC4(ann));

    ann.pos = round.away(1.2f);
    fake::ticks();
    CHECK(!hasC4(ann));
    ann.pos = round.away(0.5f);
    fake::ticks();
    CHECK(hasC4(ann));
    CHECK_EQ(told(ann, ann), 1);

    // the next throw counts anew
    round.throwIt();
    fake::ticks(1 * SECOND);
    CHECK(!hasC4(ann));
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4 pickup: a throw to the side leaves the thrower as clear of it as one straight ahead") {
    Thrown round;
    auto&  ann = round.ann;
    for (float side : {0.88f, 1.0f}) { // 0.33 and 0.45 between the boxes in both directions
        round.lie(round.away(side, 0, side));
        fake::ticks();
        ann.pos = round.away(side, 0, side);
        fake::ticks();
        CHECK_EQ(hasC4(ann), side == 1.0f);
        ann.pos = round.spot;
    }
}

TEST("c4 pickup: a teammate may take it at once, also in flight") {
    Thrown round(1);
    auto&  bob = *round.bob;
    round.lie(round.away(1, 1.2f));
    fake::of(*fake::ofType(EntityIds::DroppedC4)[0]).velocity = Vec3{0.35f, 0.15f, 0};
    bob.pos = round.away(1.3f);
    fake::ticks();
    CHECK(hasC4(bob));
    CHECK(!hasC4(round.ann));
}

TEST("c4 pickup: the left click also works for who has just thrown it") {
    Thrown round;
    fake::attack(round.ann, *fake::ofType(EntityIds::DroppedC4)[0]);
    CHECK(hasC4(round.ann));
    fake::ticks(5);
    CHECK_EQ(told(round.ann, round.ann), 1);
    CHECK_EQ(c4Count(), 1);
}

TEST("c4 pickup: a click and a touch in the same tick are one pickup") {
    Thrown round(2);
    round.eve->pos = round.spot;
    fake::attack(*round.bob, *fake::ofType(EntityIds::DroppedC4)[0]);
    fake::ticks(5);
    CHECK(hasC4(*round.bob));
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(told(round.ann, *round.bob) + told(round.ann, *round.eve), 1);
}

TEST("c4 pickup: never by defenders, the dead, the spectators or those who are leaving") {
    Thrown round(2);
    auto & bob = *round.bob, &eve = *round.eve;
    round.cid.pos = round.spot;
    fake::ticks(5);
    CHECK(!hasC4(round.cid));

    fake::hurt(bob, nullptr, 1000);
    bob.pos = round.spot;
    fake::ticks(5);
    CHECK(!hasC4(bob));
    fake::respawn(bob); // sees the picture of a teammate now
    for (int i = 0; i < 5; ++i) bob.pos = round.spot, fake::ticks();
    CHECK(!hasC4(bob));

    fake::ticks(2 * SECOND);
    CHECK(TeamSelection::apply(eve, TeamEnum::Spectator, true) == TeamSelection::TeamChange::Now);
    for (int i = 0; i < 5; ++i) eve.pos = round.spot, fake::ticks();
    CHECK(!hasC4(eve));

    round.ann.pos = round.away(50); // has been clear of it
    fake::ticks();
    round.ann.pos = round.spot;
    fake::leave(round.ann);
    fake::ticks(5);
    CHECK(!hasC4(round.ann));
    CHECK(isDropped());
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4 pickup: who dies or leaves right after the touch leaves it there") {
    for (bool leaves : {false, true}) {
        Thrown round(1);
        auto&  bob = *round.bob;
        bob.pos    = round.spot;
        round.ann.pos = round.away(50);
        fake::ticks();
        CHECK(hasC4(bob));
        if (leaves) fake::leave(bob);
        else fake::hurt(bob, nullptr, 1000);
        fake::ticks(5);
        CHECK(isDropped());
        CHECK_EQ(c4Count(), 1);
        CHECK_EQ(told(round.ann, bob), 1);
    }
}

TEST("c4 pickup: the nearest of several gets it, with one message") {
    for (bool bobIsNearer : {true, false}) {
        Thrown round(2);
        round.bob->pos = round.away(bobIsNearer ? 0.2f : 0.4f);
        round.eve->pos = round.away(bobIsNearer ? -0.4f : -0.2f);
        fake::ticks(5);
        auto &nearer = bobIsNearer ? *round.bob : *round.eve, &other = bobIsNearer ? *round.eve : *round.bob;
        CHECK(hasC4(nearer));
        CHECK(!hasC4(other));
        CHECK_EQ(c4Count(), 1);
        CHECK_EQ(told(round.ann, nearer), 1);
        CHECK_EQ(told(round.ann, other), 0);
    }
}

TEST("c4 pickup: the hand stays as it is: slot, trigger, reload and inspection") {
    Thrown round(1);
    auto&  bob    = *round.bob;
    auto   looks  = [&] { return prop::nativeInt(bob, prop::kInspectSeq).value_or(0); };
    fake::select(bob, 1); // the pistol
    fake::ticks(1 * SECOND);
    fake::click(bob);
    fake::ticks(1 * SECOND);
    fake::drop(bob); // Q
    fake::ticks(2);
    CHECK_EQ(prop::nativeString(bob, prop::kStateReload).value_or(""), "reloading");
    int before = looks(), sent = bob.inventoriesSent;
    bob.pos = round.spot;
    fake::ticks(2);
    CHECK(hasC4(bob));
    CHECK_EQ(bob.slot, 1);
    CHECK_EQ(looks(), before);
    CHECK_EQ(prop::nativeString(bob, prop::kStateReload).value_or(""), "reloading");
    // The whole inventory would end the burst on the client.
    CHECK_EQ(bob.inventoriesSent, sent);

    // With the trigger held
    fake::ticks(5 * SECOND);
    fake::select(bob, Thrown::C4);
    fake::drop(bob);
    fake::select(bob, KNIFE);
    bob.pos = round.away(10);
    fake::ticks(1 * SECOND);
    round.lie(round.spot);
    fake::use(bob);
    fake::ticks(2);
    sent    = bob.inventoriesSent;
    bob.pos = round.spot;
    fake::ticks(2);
    CHECK(hasC4(bob));
    CHECK(bob.inUse.has_value());
    CHECK_EQ(bob.slot, KNIFE);
    CHECK_EQ(bob.inventoriesSent, sent);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4 pickup: into the empty hand it has to be raised, like after a click") {
    Thrown round(1);
    auto&  bob = *round.bob;
    fake::select(bob, Thrown::C4);
    fake::ticks(1 * SECOND);
    bob.pos = round.spot;
    fake::ticks();
    CHECK(hasC4(bob));
    CHECK(!ItemRaise::isRaised(bob));
    fake::ticks(1 * SECOND);
    CHECK(ItemRaise::isRaised(bob));
}

TEST("c4 pickup: a bot does not take it by standing there") {
    Thrown round(1, true);
    auto&  bot = *round.bot;
    bot.pos    = round.spot;
    fake::ticks(2 * SECOND);
    CHECK(!hasC4(bot));
    round.bob->pos = round.away(0.4f); // further away than the bot
    fake::ticks();
    CHECK(hasC4(*round.bob));

    // The left click is its way to pick it up, as before.
    round.bob->pos = round.away(30);
    fake::select(*round.bob, Thrown::C4);
    fake::drop(*round.bob);
    fake::ticks();
    fake::attack(bot, *fake::ofType(EntityIds::DroppedC4)[0]);
    CHECK(hasC4(bot));
}

TEST("c4 pickup: in the buying phase and after the round, but nothing is left of it in the next one") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    auto throwAndTouch = [&] {
        fake::select(ann, Thrown::C4);
        fake::drop(ann);
        fake::ticks();
        CHECK(isDropped());
        Vec3 there = ann.pos;
        ann.pos    = math::add(there, Vec3{0, 0, 1.2f});
        fake::ticks();
        CHECK(isDropped());
        ann.pos = there;
        fake::ticks();
        CHECK(hasC4(ann));
        CHECK_EQ(c4Count(), 1);
    };
    throwAndTouch();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::hurt(cid, nullptr, 1000);
    CHECK(runUntil("bombplant.roundend", 20));
    fake::ticks(5);
    throwAndTouch();
    fake::select(ann, Thrown::C4);
    fake::drop(ann); // lies there when the next round begins
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK(!isDropped());
    CHECK(hasC4(ann));
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(fake::logged("E "), 0);
}
