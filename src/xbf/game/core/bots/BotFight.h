#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

#include <cstdint>
#include <optional>

class Player;

namespace xbf::game {

// Sees, aims and shoots for one bot, with the same guns, times and spread as everybody else. It only knows what a player
// could see: nothing behind walls or smoke, behind its back, or while it is blinded.
class BotFight {
public:
    // Every tick. True: an enemy is in sight, the bot turns to them and shoots.
    bool update(Player& bot);
    // Somebody hit the bot: it turns round.
    void hurtFrom(Vec3 const& place);
    // A shot from there: it looks about there, unless it knows better.
    void hears(Player& bot, Vec3 const& place);
    [[nodiscard]] bool hasEnemy() const { return mEnemy.has_value(); }
    // Just hit, by somebody it does not see yet: no time to go on with the C4.
    [[nodiscard]] bool isAlarmed() const;
    // The enemy in sight is too far away for the gun in the hand: the place to go to.
    [[nodiscard]] std::optional<Vec3> tooFar(Player& bot) const;
    // Lets the trigger go. Not the C4 or the defuser.
    void stop(Player& bot);

    // Where the enemy was last seen or shot from, for a few seconds after it.
    [[nodiscard]] std::optional<Vec3> suspect() const;
    // Nothing to shoot at: fills the magazine when it is half empty. Holds a gun again after something else.
    void prepare(Player& bot);

private:
    Player* findEnemy(Player& bot) const;
    void    aim(Player& bot, Player& enemy);
    void    shoot(Player& bot, Player const& enemy);

    std::optional<PlayerId> mEnemy;
    std::uint64_t           mSince      = 0; // tick of the server: the enemy came in sight
    std::uint64_t           mSuspectEnd = 0;
    Vec3                    mSuspect{0, 0, 0};
    Vec3                    mMiss{0, 0, 0}; // how far it aims past the enemy: a unit vector scaled by the distance later
    bool                    mAtHead     = false;
    bool                    mPressed    = false; // the trigger
    std::uint64_t           mNextPress  = 0;
    std::uint64_t           mRelease    = 0;
    std::uint64_t           mAlarmEnd = 0, mNextAlarm = 0;
};

} // namespace xbf::game
