#pragma once

#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>
#include <vector>

class Player;

// Which grenade a bot throws, and where. Only one that hurts or blinds no teammate.
namespace xbf::game::BotGrenades {

struct Place {
    enum class Why {
        Enemy,   // somebody is there, out of sight
        Entry,   // the bomb site the team is about to enter
        Cover,   // the planted C4, to defuse it behind smoke
        Defuser, // somebody is defusing there
    };
    Why  why;
    Vec3 at; // feet
};

struct Plan {
    std::string productId;
    Vec3        target;
    double      within; // blocks: near enough
};

// Out of what it carries, for the first of these places where one makes sense.
std::optional<Plan> choose(Player& bot, std::vector<Place> const& places);
// As long as it has not let go of it: a teammate may have come nearer, or look there now.
bool isSafe(Player& bot, Plan const& plan);
// It lets go of it now: the others do not throw at the same place for a while.
void thrown(Player& bot, Plan const& plan);
// A fragmentation grenade of a teammate is about to explode so near that it should not go on.
bool isBlastNear(Player& bot);
void clear(RoomId room);

} // namespace xbf::game::BotGrenades
