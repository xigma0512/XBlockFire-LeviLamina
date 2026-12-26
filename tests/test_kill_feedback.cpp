// What a hit and a kill look and sound like to whoever made them: the mark around the crosshair, the particles
// where the enemy fell, and the sound.

#include "GameTest.h"

#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"

#include <algorithm>

using namespace check;
using namespace xbf;
using namespace xbf::game;

namespace {

// "hit" or "kill": the mark around the crosshair now. The codes are those of HitMarker.cpp and gen_rp.py.
std::string mark(fake::Actor const& player) {
    char const* names[] = {"hit", "kill"};
    std::string found;
    for (int kind = 0; kind < 2; ++kind)
        for (int step = 0; step < 3; ++step)
            if (player.subtitle.contains("§m§" + std::to_string(kind) + "§" + std::to_string(step) + "§r")) found += names[kind];
    return found;
}

int bursts(fake::Actor const& player) {
    return (int)std::ranges::count(player.particles, "xblockfire:kill_burst", &fake::Particle::id);
}

int killSounds(fake::Actor const& player) {
    return (int)std::ranges::count_if(player.sounds, [](auto const& sound) { return sound.starts_with("xblockfire.kill"); });
}

bool nothing(fake::Actor const& player) {
    return mark(player).empty() && !bursts(player) && !killSounds(player);
}

struct Round : Game {
    fake::Actor &ann = attacker("Ann"), &bob = attacker("Bob");
    fake::Actor &cid = defender("Cid"), &dee = defender("Dee"), &eve = defender("Eve");

    Round() {
        start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
    }
    void shoot(fake::Actor& shooter, fake::Actor& victim, int damage, bool headshot = false) {
        DamageSystem::applyPlayerDamage(shooter, victim, damage, "ak47", headshot);
        fake::ticks(2);
    }
};

} // namespace

TEST("kill feedback: mark, particles and sound, for the killer alone") {
    Round game;
    game.shoot(game.ann, game.cid, 1000);
    CHECK_EQ(mark(game.ann), "kill");
    CHECK_EQ(bursts(game.ann), 1);
    CHECK_EQ(killSounds(game.ann), 1);
    for (auto* other : {&game.bob, &game.cid, &game.dee, &game.eve}) CHECK(nothing(*other));

    fake::ticks(SECOND / 2); // the next enemy is not covered
    CHECK_EQ(mark(game.ann), "");
}

TEST("kill feedback: a head shot looks the same and sounds different") {
    Round game;
    game.shoot(game.ann, game.cid, 1000, true);
    CHECK_EQ(mark(game.ann), "kill");
    CHECK_EQ(std::ranges::count(game.ann.sounds, "xblockfire.kill_headshot"), 1);
    CHECK_EQ(killSounds(game.ann), 1);
}

TEST("kill feedback: a hit has a short mark of its own, which does not replace that of a kill") {
    Round game;
    game.shoot(game.ann, game.cid, 1);
    CHECK_EQ(mark(game.ann), "hit");
    CHECK_EQ(bursts(game.ann), 0);
    CHECK_EQ(mark(game.cid), "");
    fake::ticks(SECOND / 4);
    CHECK_EQ(mark(game.ann), "");

    game.shoot(game.ann, game.cid, 1000);
    game.shoot(game.ann, game.dee, 1);
    CHECK_EQ(mark(game.ann), "kill");

    // Fire and explosions say nothing: whoever throws blindly would learn that somebody is there.
    applyAreaDamage(game.eve, 1, idOf(game.bob), "fragmentation");
    fake::ticks(2);
    CHECK(nothing(game.bob));
}

TEST("kill feedback: the knife, a grenade and a fall count too") {
    Round game;
    DamageSystem::applyPlayerDamage(game.ann, game.cid, 1000, "knife");
    fake::ticks(2);
    CHECK_EQ(mark(game.ann), "kill");
    CHECK_EQ(killSounds(game.ann), 1);
    fake::ticks(1 * SECOND);
    applyAreaDamage(game.dee, 1000, idOf(game.ann), "fragmentation");
    fake::ticks(2);
    CHECK_EQ(mark(game.ann), "kill");
    CHECK_EQ(killSounds(game.ann), 2);

    game.shoot(game.bob, game.eve, 1);
    fake::hurt(game.eve, nullptr, 1000);
    fake::ticks(8);
    CHECK_EQ(mark(game.bob), "kill");
    CHECK_EQ(killSounds(game.bob), 1);
}

TEST("kill feedback: none for a teammate, for oneself, or for the C4") {
    Round game;
    applyAreaDamage(game.bob, 1000, idOf(game.ann), "fragmentation");
    applyAreaDamage(game.cid, 1000, idOf(game.cid), "incendiary_grenade");
    applyAreaDamage(game.dee, 1000, std::nullopt, "c4");
    fake::ticks(2);
    for (auto* player : {&game.ann, &game.bob, &game.cid, &game.dee, &game.eve}) CHECK(nothing(*player));
}

TEST("kill feedback: the dead who watch the killer get the same, the others nothing") {
    Round game;
    game.shoot(game.eve, game.bob, 1000);
    fake::ticks(3 * SECOND);
    CHECK(TeammateView::watchedBy(game.bob) == &game.ann.player());
    game.shoot(game.dee, game.ann, 1);
    game.shoot(game.ann, game.dee, 1);
    CHECK_EQ(mark(game.bob), "hit");
    game.shoot(game.ann, game.dee, 1000, true);
    for (auto* player : {&game.ann, &game.bob}) {
        CHECK_EQ(mark(*player), "kill");
        CHECK_EQ(bursts(*player), 1);
        CHECK_EQ(killSounds(*player), 1);
    }
    CHECK(game.bob.subtitle.contains("正在觀戰") && game.bob.subtitle.contains("Ann"));
    CHECK(nothing(game.cid));
}

TEST("kill feedback: the scope stays, and nothing is left after the match") {
    Round game;
    gameEvents::scopeChanged().emit(game.ann, true);
    game.shoot(game.ann, game.cid, 1000);
    CHECK(game.ann.subtitle.contains("§s§c§o§p§e§r"));
    CHECK_EQ(mark(game.ann), "kill");
    gameEvents::scopeChanged().emit(game.ann, false);
    game.stop(false);
    fake::ticks(2 * SECOND);
    CHECK_EQ(mark(game.ann), "");
}
