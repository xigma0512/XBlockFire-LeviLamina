// Who sees whom through the walls, and what they see above the heads. How it is drawn and sent is not tested here.

#include "GameTest.h"

#include "xbf/api/Events.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/xray/TeamXray.h"

#include <algorithm>
#include <map>
#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;
using fake::xrayExtras;
using fake::xrayMark;

namespace {
constexpr int NOTHING = 0, ALLY = 1, ATTACKER = 3, DEFENDER = 5; // gen_rp.py: XRAY_COLORS
}

TEST("x-ray: the marks of every pair of teams") {
    using enum xray::Team;
    using xray::markFor;
    for (bool visible : {false, true}) {
        CHECK_EQ(markFor(Attacker, Attacker, visible), ALLY + visible);
        CHECK_EQ(markFor(Defender, Defender, visible), ALLY + visible);
        CHECK_EQ(markFor(Spectator, Attacker, visible), ATTACKER + visible);
        CHECK_EQ(markFor(Spectator, Defender, visible), DEFENDER + visible);
        CHECK_EQ(markFor(Attacker, Defender, visible), NOTHING);
        CHECK_EQ(markFor(Defender, Attacker, visible), NOTHING);
        for (auto team : {None, Attacker, Defender, Spectator}) {
            CHECK_EQ(markFor(team, Spectator, visible), NOTHING);
            CHECK_EQ(markFor(team, None, visible), NOTHING);
            CHECK_EQ(markFor(None, team, visible), NOTHING);
        }
    }
}

TEST("x-ray: spectators see both teams, the dead only their own") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    fake::ticks(5);
    CHECK_EQ(xrayMark(eve, ann), NOTHING); // the lobby
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    CHECK_EQ(xrayMark(eve, ann), ATTACKER);
    CHECK_EQ(xrayMark(eve, cid), DEFENDER);
    CHECK_EQ(xrayMark(ann, eve), NOTHING);
    CHECK_EQ(xrayMark(ann, bob), ALLY);
    CHECK_EQ(xrayMark(ann, cid), NOTHING);
    CHECK_EQ(xrayMark(cid, ann), NOTHING);

    shootDown(ann, cid);
    CHECK(!MemberManager::isFighting(cid));
    CHECK_EQ(xrayMark(cid, ann), NOTHING); // at the place of the own death
    fake::ticks(2 * SECOND);
    CHECK(TeammateView::watchedBy(cid)); // in the own team, or the marks would show the enemies
    CHECK_EQ(xrayMark(cid, ann), NOTHING);
    CHECK_EQ(xrayMark(cid, dan), ALLY);
    CHECK_EQ(xrayMark(eve, cid), NOTHING);

    // An admin takes the dead player out of the team, and puts the player back into it.
    TeamSelection::apply(cid, TeamEnum::Spectator, true);
    CHECK_EQ(xrayMark(cid, ann), ATTACKER);
    CHECK_EQ(xrayMark(cid, dan), DEFENDER);
    TeamSelection::apply(cid, TeamEnum::Defender, true);
    CHECK_EQ(xrayMark(cid, ann), NOTHING);

    // Whoever joins a team stops seeing the other one at once, not with the next round.
    TeamSelection::apply(eve, TeamEnum::Attacker, false);
    CHECK(!MemberManager::isFighting(eve));
    CHECK_EQ(xrayMark(eve, ann), ALLY);
    CHECK_EQ(xrayMark(eve, dan), NOTHING);

    game.stop(false);
    fake::ticks(20);
    CHECK_EQ(xrayMark(eve, ann), NOTHING);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("x-ray: a reconnecting player never counts as a spectator") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::leave(bob);
    fake::ticks(5);

    // Still connecting: known to the server, but not in the room yet. Asking for the team registers the player.
    auto& again = beginToJoin("Bob");
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Spectator);
    CHECK_EQ(xrayMark(again, ann), NOTHING);
    CHECK_EQ(xrayMark(again, cid), NOTHING);
    events::playerJoin().emit(again);
    CHECK_EQ(xrayMark(again, ann), ALLY);
    CHECK_EQ(xrayMark(again, cid), NOTHING);

    auto& late = fake::join("Fay"); // was not in this match
    CHECK_EQ(xrayMark(late, ann), ATTACKER);
    CHECK_EQ(xrayMark(late, cid), DEFENDER);
}

TEST("x-ray: attackers and spectators see the C4") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(xrayExtras(eve), 0u);
    C4Manager::dropFrom(ann);
    ann.pos = math::add(ann.pos, Vec3{3, 0, 0}); // or she would pick it up
    fake::ticks(2);
    CHECK_EQ(xrayExtras(ann), 1u);
    CHECK_EQ(xrayExtras(eve), 1u);
    CHECK_EQ(xrayExtras(cid), 0u);
}

TEST("x-ray: smoke counts as a wall, but shows no enemy") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    Vec3 const middle = math::add(ann.pos, Vec3{0, 1, 0});
    Vec3 const before = math::add(middle, Vec3{20, 0, 0}), behind = math::add(middle, Vec3{-20, 0, 0});
    Vec3 const above  = math::add(middle, Vec3{0, 12, 0});
    CHECK(!fake::xrayHidden(eve, before, behind));
    AreaEffectSystem::createSmoke(dimensionOf(ann), ann.pos, 15 * SECOND);
    CHECK(fake::xrayHidden(eve, before, behind)); // through it
    CHECK(fake::xrayHidden(eve, before, middle)); // into it
    CHECK(fake::xrayHidden(eve, middle, behind)); // out of it
    CHECK(!fake::xrayHidden(eve, before, math::add(middle, Vec3{10, 0, 0}))); // in front of it
    CHECK(!fake::xrayHidden(eve, math::add(above, Vec3{20, 0, 0}), above));   // over it
    CHECK(!AreaEffectSystem::isSmokeBetween(dimensionOf(ann) + 1, before, behind));

    // For the players too, but only their teammates have a mark at all.
    CHECK(fake::xrayHidden(ann, before, behind));
    CHECK(fake::xrayHidden(cid, before, behind));
    CHECK_EQ(xrayMark(cid, dan), ALLY);
    CHECK_EQ(xrayMark(cid, ann), NOTHING);
    CHECK_EQ(xrayMark(ann, cid), NOTHING);

    AreaEffectSystem::clearAll();
    CHECK(!fake::xrayHidden(eve, before, behind));
    AreaEffectSystem::createSmoke(dimensionOf(ann), ann.pos, 15 * SECOND);
    fake::ticks(15 * SECOND - 15);
    CHECK(fake::xrayHidden(eve, before, behind)); // it gets thinner
    fake::ticks(10);
    CHECK(!fake::xrayHidden(eve, before, behind));
}

TEST("above the heads: spectators see the health of everybody alive, and who has the C4") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    fake::ticks(30);
    CHECK(eve.variants.empty()); // the lobby
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);

    constexpr int WITH_C4 = 1000;
    auto above = [&](fake::Actor& target) { return eve.variants[target.id]; };
    CHECK_EQ(above(ann), WITH_C4 + 100);
    CHECK_EQ(above(cid), 100);

    cid.health = 20;
    fake::ticks(2);
    CHECK_EQ(above(cid), 50);
    cid.health = 0.5f; // of 40
    fake::ticks(2);
    CHECK_EQ(above(cid), 2);

    C4Manager::dropFrom(ann);
    ann.pos = math::add(ann.pos, Vec3{3, 0, 0}); // or she would pick it up
    fake::ticks(2);
    CHECK_EQ(above(ann), 100);

    shootDown(ann, cid);
    fake::ticks(2);
    CHECK(!MemberManager::isFighting(cid));
    CHECK(!eve.variants.contains(cid.id));
    CHECK(eve.variants.contains(dan.id));

    // In a team now: nothing of the other one stays.
    TeamSelection::apply(eve, TeamEnum::Attacker, false);
    fake::ticks(2);
    CHECK(&fake::of(*TeammateView::watchedBy(eve)) == &ann); // the only teammate: no tag either, see below
    CHECK(eve.variants.empty());
    TeamSelection::apply(cid, TeamEnum::Spectator, true);
    fake::ticks(2);
    CHECK_EQ(cid.variants.size(), 2u);

    game.stop(false);
    fake::ticks(20);
    CHECK(cid.variants.empty());
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("above the heads: players see their teammates, never an enemy") {
    constexpr int WITH_C4 = 1000;
    using Variants        = std::map<PlayerId, int>;

    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& gil = game.attacker("Gil");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& fay = game.defender("Fay");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);

    std::vector<fake::Actor*> attackers{&ann, &bob, &gil};
    auto has     = [](fake::Actor* player) { return fake::countItems(*player, ItemIds::C4) > 0; };
    auto carrier = *std::ranges::find_if(attackers, has);
    auto checkAttackers = [&](int ofCarrier) {
        for (auto* viewer : attackers) {
            Variants expected; // not the own one
            for (auto* target : attackers)
                if (target != viewer) expected[target->id] = target == carrier ? ofCarrier : 100;
            CHECK(viewer->variants == expected);
        }
    };
    checkAttackers(WITH_C4 + 100);
    CHECK(cid.variants == (Variants{{dan.id, 100}, {fay.id, 100}}));
    CHECK(dan.variants == (Variants{{cid.id, 100}, {fay.id, 100}}));

    C4Manager::dropFrom(*carrier);
    for (auto* player : attackers) player->pos = math::add(player->pos, Vec3{3, 0, 0}); // or one would pick it up
    dan.health = 10;
    fake::ticks(2);
    checkAttackers(100);
    CHECK(cid.variants == (Variants{{dan.id, 25}, {fay.id, 100}}));

    // The dead: gone for the teammates, who are still there for them. No enemy either.
    shootDown(ann, cid);
    fake::ticks(2 * SECOND + 2); // the place of the own death first
    CHECK(!MemberManager::isFighting(cid));
    CHECK(dan.variants == Variants{{fay.id, 100}});

    // Not above the head the dead look out of.
    auto watched = [&] { return &fake::of(*TeammateView::watchedBy(cid)); };
    CHECK(watched() == &dan || watched() == &fay);
    auto& seen = watched() == &dan ? fay : dan;
    CHECK(cid.variants == Variants{{seen.id, &seen == &dan ? 25 : 100}});
    fake::use(cid); // the next teammate
    fake::ticks(3);
    CHECK(watched() == &seen);
    CHECK_EQ(cid.variants.size(), 1u);
    CHECK(cid.variants.contains((&seen == &dan ? fay : dan).id));

    // Still connecting: nothing yet.
    fake::leave(bob);
    auto& again = beginToJoin("Bob");
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Spectator);
    fake::ticks(5);
    CHECK(again.variants.empty());
    events::playerJoin().emit(again);
    fake::ticks(2);
    auto& other = &fake::of(*TeammateView::watchedBy(again)) == &ann ? gil : ann;
    CHECK(again.variants == Variants{{other.id, 100}});

    // The other team: only that one from now on.
    TeamSelection::apply(cid, TeamEnum::Attacker, true);
    fake::ticks(2);
    auto& left = watched() == &ann ? gil : ann;
    CHECK(cid.variants == Variants{{left.id, 100}});

    game.stop(false);
    fake::ticks(20);
    for (auto* player : {&ann, &again, &gil, &cid, &dan, &fay}) CHECK(player->variants.empty());
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("above the heads: nothing stays when the plugin is disabled") {
    Game  game;
    game.attacker("Ann");
    game.defender("Cid");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::ticks(5);
    CHECK_EQ(eve.variants.size(), 2u);
    fake::disable();
    CHECK(eve.variants.empty());
}
