// The health packs of the deathmatch: what leaves one, where, who gets it, and when it is gone.

#include "GameTest.h"

#include "xbf/game/core/drops/DropScatter.h"
#include "xbf/game/core/drops/HealthPacks.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/MatchSettings.h"

#include <cmath>
#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr char const* PACK     = "xblockfire:health_pack";
constexpr char const* EXPIRING = "xblockfire:expiring";
constexpr char const* SOUND    = "random.orb";

std::vector<fake::Actor*> packs() { return fake::ofType(PACK); }

// Far from each other and from the spawns of the map.
Vec3 place(int number) { return Vec3{1000.5f + 100.0f * number, 86, 0.5f}; }
AABB box(Vec3 const& min, Vec3 const& max) { return AABB{min, max}; }

struct Deathmatch : Game {
    void begin(MatchSettings::DeathmatchRules const& rules = {}) {
        auto config       = MatchSettings::get();
        config.deathmatch = rules;
        CHECK(MatchSettings::set(config).corrections.empty());
        setMode(GameModeEnum::Deathmatch);
        start();
        CHECK(runUntil("deathmatch.action", 15 * SECOND));
    }
};

// Dies there by this player's hand, or by nobody's. Until the death has been counted.
void die(fake::Actor& victim, fake::Actor* killer, Vec3 const& where) {
    victim.pos = where;
    fake::hurt(victim, killer ? &killer->player() : nullptr, 1000);
    fake::ticks(6);
    CHECK(!MemberManager::isFighting(victim));
}

void comeBack(fake::Actor& victim) {
    fake::respawn(victim);
    for (int i = 0; i < 10 * SECOND && !MemberManager::isFighting(victim); ++i) fake::ticks();
    fake::ticks(2);
    CHECK(MemberManager::isFighting(victim));
}

} // namespace

TEST("health pack: the kill of an enemy leaves one, for whoever is wounded and walks into it") {
    for (bool byEnemy : {false, true}) {
        Deathmatch game;
        auto &     ann = game.attacker("Ann"), &bob = game.attacker("Bob");
        auto &     cid = game.defender("Cid"), &dee = game.defender("Dee");
        game.begin();
        ann.pos = place(5);
        CHECK(packs().empty());
        die(cid, &ann, place(0));
        CHECK_EQ(packs().size(), 1u);
        if (packs().empty()) return;
        CHECK(math::distance(packs()[0]->pos, place(0)) < 0.01);

        auto& taker  = byEnemy ? dee : bob;
        taker.health = taker.maxHealth; // needs nothing: it stays for somebody else
        taker.pos    = place(0);
        fake::ticks(1 * SECOND);
        CHECK_EQ(packs().size(), 1u);
        CHECK(!fake::heard(taker, SOUND));

        taker.health = 3;
        taker.pos    = math::add(place(0), Vec3{1, 0, 0}); // beside it
        fake::ticks(5);
        CHECK_EQ(taker.health, 3.0f);
        taker.pos = math::add(place(0), Vec3{0.5f, 0, 0});
        fake::ticks(2);
        CHECK_EQ(taker.health, taker.maxHealth);
        CHECK(packs().empty());
        CHECK(fake::heard(taker, SOUND));
        CHECK(!fake::heard(ann, SOUND));
        CHECK(taker.actionBar.empty());

        taker.health = 3; // only once
        fake::ticks(1 * SECOND);
        CHECK_EQ(taker.health, 3.0f);
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("health pack: one each, and nothing for the dead and those who watch") {
    Deathmatch game;
    auto &     ann = game.attacker("Ann"), &bob = game.attacker("Bob");
    auto &     cid = game.defender("Cid"), &dee = game.defender("Dee");
    game.begin();
    ann.pos = place(5);
    dee.pos = place(6);
    die(cid, &ann, place(0));
    TeamSelection::apply(bob.player(), TeamEnum::Spectator, true);
    fake::ticks(2);
    bob.health = cid.health = 1;
    bob.pos = cid.pos = place(0);
    fake::ticks(1 * SECOND);
    CHECK_EQ(packs().size(), 1u);
    CHECK_EQ(bob.health, 1.0f);

    // Killed on it, but the death does not count yet.
    dee.pos = place(0);
    fake::hurt(dee, nullptr, 1000);
    fake::ticks(8);
    CHECK_EQ(packs().size(), 1u);

    comeBack(dee);
    die(dee, &ann, math::add(place(0), Vec3{0.95f, 0, 0})); // far enough to lie there
    CHECK_EQ(packs().size(), 2u);
    // Both are touched at once: the second one is left.
    ann.health = 5;
    ann.pos    = math::add(place(0), Vec3{0.45f, 0, 0});
    fake::ticks(2);
    CHECK_EQ(ann.health, ann.maxHealth);
    CHECK_EQ(packs().size(), 1u);
}

TEST("health pack: the nearest of two gets it") {
    Deathmatch game;
    auto &     ann = game.attacker("Ann"), &bob = game.attacker("Bob");
    auto&      cid = game.defender("Cid");
    game.begin();
    ann.pos = bob.pos = place(5);
    die(cid, &ann, place(0));
    ann.health = bob.health = 5;
    ann.pos = math::add(place(0), Vec3{0.5f, 0, 0});
    bob.pos = math::add(place(0), Vec3{-0.1f, 0, 0});
    fake::ticks(2);
    CHECK_EQ(ann.health, 5.0f);
    CHECK_EQ(bob.health, bob.maxHealth);
}

TEST("health pack: only the kill of an enemy leaves one, and only in a deathmatch") {
    {
        Deathmatch game;
        auto&      ann = game.attacker("Ann");
        auto &     cid = game.defender("Cid"), &dee = game.defender("Dee");
        game.begin();
        ann.pos = place(5);
        die(cid, nullptr, place(0)); // a fall
        comeBack(cid);
        die(cid, &cid, place(0));
        comeBack(cid);
        die(cid, &dee, place(0));
        CHECK(packs().empty());
        comeBack(cid);
        die(cid, &ann, place(0));
        CHECK_EQ(packs().size(), 1u);
    }
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    die(cid, &ann, place(0));
    CHECK(packs().empty());
}

TEST("health pack: gone after 15 seconds, and shows it for the last three") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin();
    ann.pos = place(5);
    die(cid, &ann, place(0));
    auto expiring = [] { return !packs().empty() && getPropertyBool(packs()[0]->player(), EXPIRING).value_or(false); };
    fake::ticks(11 * SECOND);
    CHECK_EQ(packs().size(), 1u);
    CHECK(!expiring());
    fake::ticks(2 * SECOND);
    CHECK(expiring());
    fake::ticks(1 * SECOND);
    CHECK_EQ(packs().size(), 1u);
    fake::ticks(2 * SECOND);
    CHECK(packs().empty());
}

TEST("health pack: the admin's time, or none at all, from the next match on") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin({.healthPackSeconds = 5});
    auto config                   = MatchSettings::get();
    config.deathmatch.healthPacks = false; // for the match after this one
    MatchSettings::set(config);
    ann.pos = place(5);
    die(cid, &ann, place(0));
    fake::ticks(4 * SECOND);
    CHECK_EQ(packs().size(), 1u);
    fake::ticks(2 * SECOND);
    CHECK(packs().empty());

    game.stop(true);
    CHECK(runUntil("deathmatch.pre_start", 5 * SECOND));
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    fake::respawn(cid);
    ann.pos = place(5);
    die(cid, &ann, place(0));
    CHECK(packs().empty());
}

TEST("health pack: lies where it can be reached") {
    struct Case {
        char const*       what;
        std::vector<AABB> walls;
        Vec3              death;
        AABB              area; // where the pack may be
    };
    auto at = [](double x, double y, double z) { return math::add(place(0), math::v3(x, y, z)); };
    for (auto const& [what, walls, death, area] : {
             Case{"killed in the air", {}, at(0, 9, 0), box(at(-0.01, 0, -0.01), at(0.01, 0, 0.01))},
             Case{"on a roof", {box(at(-5, 0, -5), at(5, 3, 5))}, at(0, 4, 0), box(at(-0.01, 3, -0.01), at(0.01, 3, 0.01))},
             Case{"against a wall", {box(at(0.3, 0, -9), at(0.5, 3, 9))}, at(0, 0, 0), box(at(-3, 0, -3), at(-0.1, 0, 3))},
             Case{"on stairs", {box(at(0.1, 0, -9), at(9, 0.5, 9))}, at(0, 0, 0), box(at(-0.01, 0.5, -0.01), at(0.01, 0.5, 0.01))},
             // Nowhere is enough room: where the player was, so somebody else can be there too.
             Case{"in a shaft", {box(at(-2, 0, -2), at(-0.35, 3, 2)), box(at(0.35, 0, -2), at(2, 3, 2)), box(at(-2, 0, -2), at(2, 3, -0.35)),
                  box(at(-2, 0, 0.35), at(2, 3, 2))}, at(0, 0, 0), box(at(-0.01, 0, -0.01), at(0.01, 0, 0.01))},
         }) {
        for (int i = 0; i < 20; ++i) {
            Deathmatch game;
            auto&      ann = game.attacker("Ann");
            auto&      cid = game.defender("Cid");
            game.begin();
            ann.pos             = place(5);
            fake::world().walls = walls;
            die(cid, &ann, death);
            bool good = packs().size() == 1;
            if (good) {
                auto const& pos = packs()[0]->pos;
                good = pos.x >= area.min.x - 1e-3 && pos.x <= area.max.x + 1e-3 && pos.z >= area.min.z - 1e-3 && pos.z <= area.max.z + 1e-3
                    && std::abs(pos.y - area.min.y) < 1e-3;
                if (!good) std::cout << "    " << what << ": at " << pos.x - place(0).x << " " << pos.y - 86 << " " << pos.z - place(0).z << "\n";
            } else std::cout << "    " << what << ": " << packs().size() << " packs\n";
            CHECK(good);
            if (!good || packs()[0]->pos.x == at(0, 0, 0).x) break; // not drawn at random
        }
    }

    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin();
    ann.pos              = place(5);
    fake::world().ground = -1000;
    die(cid, &ann, place(0));
    CHECK(packs().empty());
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("health pack: not through a wall") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin();
    ann.pos             = place(5);
    fake::world().walls = {box(math::add(place(0), Vec3{0.3f, 0, -9}), math::add(place(0), Vec3{0.4f, 3, 9}))};
    die(cid, &ann, place(0));
    CHECK_EQ(packs().size(), 1u);
    if (packs().empty()) return;
    ann.health = 5;
    for (float z = -3; z <= 3; z += 0.1f) {
        ann.pos = math::add(place(0), Vec3{0.7f, 0, z});
        fake::ticks();
    }
    CHECK_EQ(ann.health, 5.0f);
}

TEST("health pack: those of one place lie apart, and there is a limit") {
    Deathmatch                game;
    auto&                     ann = game.attacker("Ann");
    std::vector<fake::Actor*> victims;
    for (int i = 0; i < 18; ++i) victims.push_back(&game.defender("D" + std::to_string(i)));
    game.begin();
    ann.pos = place(5);
    auto dieTogether = [&](std::size_t from, std::size_t to, auto const& where) {
        for (std::size_t i = from; i < to; ++i) {
            victims[i]->pos = where(i);
            fake::hurt(*victims[i], &ann.player(), 1000);
        }
        fake::ticks(6);
    };
    dieTogether(0, 3, [](std::size_t) { return place(0); });
    auto three = packs();
    CHECK_EQ(three.size(), 3u);
    for (std::size_t i = 0; i < three.size(); ++i)
        for (std::size_t j = 0; j < i; ++j) CHECK(math::distance(three[i]->pos, three[j]->pos) >= 0.8);
    fake::ticks();
    dieTogether(3, 18, [](std::size_t i) { return place(10 + (int)i); });
    CHECK_EQ(packs().size(), 16u);
    bool last = false;
    for (auto* pack : packs()) last = last || math::distance(pack->pos, place(27)) < 0.01;
    CHECK(last); // the oldest had to go
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("health pack: nothing is left behind") {
    enum class End { Won, Stopped, Restarted, Disabled };
    for (auto end : {End::Won, End::Stopped, End::Restarted, End::Disabled}) {
        Deathmatch game;
        auto&      ann = game.attacker("Ann");
        auto &     cid = game.defender("Cid"), &dee = game.defender("Dee");
        game.begin({.winningScore = 2});
        ann.pos = place(5);
        die(cid, &ann, place(0));
        CHECK_EQ(packs().size(), 1u);
        switch (end) {
        case End::Won:
            die(dee, &ann, place(1));
            CHECK(runUntil("deathmatch.gameover", 10));
            CHECK(packs().empty());
            fake::hurt(ann, &cid.player(), 1000); // after the end
            fake::ticks(8);
            break;
        case End::Stopped: game.stop(false); break;
        case End::Restarted: game.stop(true); break;
        case End::Disabled: fake::disable(); break;
        }
        if (end != End::Disabled) fake::ticks(5);
        CHECK(packs().empty());
        if (end == End::Disabled) fake::enable();
    }
}

TEST("health pack: a kill just before or after the admin ends the match leaves none for the next one") {
    for (bool restart : {false, true}) {
        for (int offset = -6; offset <= 8; ++offset) { // ticks from the command to the kill, which counts five ticks later
            Deathmatch game;
            auto&      ann = game.attacker("Ann");
            auto&      cid = game.defender("Cid");
            game.begin();
            ann.pos = place(5);
            cid.pos = place(0);
            if (offset > 0) game.stop(restart);
            if (offset > 0) fake::ticks(offset);
            if (MemberManager::isFighting(cid)) fake::hurt(cid, &ann.player(), 1000);
            if (offset <= 0) fake::ticks(-offset);
            if (offset <= 0) game.stop(restart);
            fake::ticks(1 * SECOND);
            if (!packs().empty()) std::cout << "    " << (restart ? "restart" : "stop") << ", kill at " << offset << "\n";
            CHECK(packs().empty());
        }
    }
}

TEST("health pack: one of a server that crashed is removed as soon as its chunk is loaded") {
    Game  game;
    auto& ann = game.attacker("Ann");
    spawnEntity(0, PACK, place(0));
    fake::ticks(3);
    CHECK(packs().empty());
    CHECK(!ann.removed);
}

TEST("health pack: one that something else removes is forgotten") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin();
    ann.pos = place(5);
    die(cid, &ann, place(0));
    CHECK_EQ(packs().size(), 1u);
    for (auto* pack : packs()) pack->removed = true;
    fake::ticks(2);
    ann.health = 5;
    ann.pos    = place(0);
    fake::ticks(5);
    CHECK_EQ(ann.health, 5.0f);
}

TEST("health pack: also for bots") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    BotManager::add(TeamEnum::Defender);
    auto& bot = *fake::ofType("minecraft:player").back();
    game.begin();
    ann.pos = place(5);
    die(cid, &ann, place(0));
    bot.health = 5;
    bot.pos    = place(0);
    fake::ticks(2);
    CHECK_EQ(bot.health, bot.maxHealth);
    CHECK(packs().empty());
}
