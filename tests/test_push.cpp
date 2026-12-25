#include "GameTest.h"

#include "xbf/game/settings/MatchSettings.h"

#include <cmath>

using namespace check;
using namespace xbf::game;

namespace {
bool near(float value, float expected) { return std::abs(value - expected) < 0.0001f; }

// Both without a push so far, `other` this far from `player`; then one tick.
void overlapFor(fake::Actor& player, fake::Actor& other, Vec3 const& offset) {
    other.pos       = xbf::math::add(player.pos, offset);
    player.velocity = other.velocity = Vec3{0, 0, 0};
    fake::ticks();
}
} // namespace

TEST("players who overlap push each other apart, as strong as in Java Edition") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    overlapFor(ann, cid, Vec3{0.3f, 0, 0.1f});
    CHECK(near(cid.velocity.x, 0.0548f)); // 2 * 0.05 * 0.3 / sqrt(0.3): both of them push both
    CHECK(near(cid.velocity.z, 0.0183f));
    CHECK(near(ann.velocity.x, -0.0548f));
    CHECK(near(ann.velocity.z, -0.0183f));
    CHECK_EQ(cid.velocity.y, 0.0f);
}

TEST("a push adds to the movement of the player") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    cid.pos      = xbf::math::add(ann.pos, Vec3{0.3f, 0, 0});
    cid.velocity = Vec3{-0.1f, 0.42f, 0.2f};
    fake::ticks();
    CHECK(near(cid.velocity.x, -0.1f + 0.0548f));
    CHECK(near(cid.velocity.y, 0.42f)); // a jump goes on
    CHECK(near(cid.velocity.z, 0.2f));
}

TEST("no push: side by side, one above the other") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    for (Vec3 offset : {Vec3{0.7f, 0, 0}, Vec3{0.1f, 2, 0}}) {
        overlapFor(ann, cid, offset);
        CHECK_EQ(ann.velocity.x, 0.0f);
        CHECK_EQ(cid.velocity.x, 0.0f);
    }
}

TEST("two at the same spot, as after a spawn, are pushed apart too") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    overlapFor(ann, cid, Vec3{0, 0, 0});
    CHECK(ann.velocity.x * cid.velocity.x < 0);
}

TEST("team mates push each other, spectators and the dead do not") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    overlapFor(ann, bob, Vec3{0.3f, 0, 0});
    CHECK(bob.velocity.x > 0);

    bob.mode = xbf::GameMode::Spectator;
    overlapFor(ann, bob, Vec3{0.3f, 0, 0});
    CHECK_EQ(ann.velocity.x, 0.0f);
    CHECK_EQ(bob.velocity.x, 0.0f);

    bob.mode = xbf::GameMode::Adventure;
    fake::hurt(bob, nullptr, 1000);
    overlapFor(ann, bob, Vec3{0.3f, 0, 0});
    CHECK_EQ(ann.velocity.x, 0.0f);
}

TEST("playerPush in match.json: 0 switches it off, too much is limited") {
    for (auto [setting, expected] : {std::pair{0.0f, 0.0f}, std::pair{0.05f, 0.0274f}, std::pair{5.0f, 0.2739f}}) {
        Game game;
        fake::disable();
        fake::ticks();
        fake::setConfig<MatchSettings::Config>("match.json", [=](auto& config) { config.playerPush = setting; });
        fake::enable();
        fake::ticks(10);
        auto& ann = game.attacker("Ann");
        auto& cid = game.defender("Cid");
        overlapFor(ann, cid, Vec3{0.3f, 0, 0});
        CHECK(near(cid.velocity.x, expected));
    }
}
