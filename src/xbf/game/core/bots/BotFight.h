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
    // What it asks of its feet, with the gun it shoots with.
    struct Footing {
        Vec3   enemyEyes;
        double steady;      // the part of a long spray that still hits the enemy; from 1 on all of it
        bool   stands;      // about to shoot, and the gun is much less accurate otherwise
        bool   crouchHelps; // the spray gets clearly smaller
        bool   isHurt;      // just now
    };

    // Every tick. True: an enemy is in sight, the bot turns to them and shoots.
    bool update(Player& bot, bool crouches = false);
    [[nodiscard]] std::optional<Footing> footing(Player& bot) const; // while an enemy is in sight
    // The gun it wants to fight with has to be loaded first.
    [[nodiscard]] bool isEmpty(Player& bot) const;
    // Every tick, when nobody is in sight: shoots at somebody it only hears there, also through smoke. False: a wall is
    // in between, or it is too far away.
    bool shootBlindly(Player& bot, Vec3 const& feet);
    // Somebody hit the bot: it turns round.
    void hurtFrom(Vec3 const& place);
    // A shot from there: it looks about there, unless it knows better.
    void hears(Player& bot, Vec3 const& place);
    [[nodiscard]] bool hasEnemy() const { return mEnemy.has_value(); }
    [[nodiscard]] std::optional<PlayerId> enemy() const { return mEnemy; }
    [[nodiscard]] Vec3 lastSeen() const { return mLastSeen; } // that enemy, or the one before
    // Where an enemy has just gone out of sight.
    [[nodiscard]] std::optional<Vec3> lost() const;
    // Just hit, by somebody it does not see yet: no time to go on with the C4.
    [[nodiscard]] bool isAlarmed() const;
    // The enemy in sight is too far away for the gun in the hand: the place to go to.
    [[nodiscard]] std::optional<Vec3> tooFar(Player& bot) const;
    // Lets the trigger go, not the C4 or the defuser, and stands up.
    void stop(Player& bot);

    // Where the enemy was last seen or shot from, for a few seconds after it.
    [[nodiscard]] std::optional<Vec3> suspect() const;
    // Nothing to shoot at: fills the magazine when it is half empty. Holds a gun again after something else.
    void prepare(Player& bot);

private:
    Player* findEnemy(Player& bot) const;
    void    aim(Player& bot, Player& enemy);
    void    lookAt(Player& bot, Vec3 const& point);
    void    shoot(Player& bot, double distance, double halfSize);
    void    crouch(Player& bot, Player& enemy, bool crouches);
    void    releaseTrigger(Player& bot);

    std::optional<PlayerId> mEnemy, mLost; // in sight; gone out of it
    std::uint64_t           mSince      = 0; // tick of the server: the enemy came in sight
    std::uint64_t           mSuspectEnd = 0;
    Vec3                    mSuspect{0, 0, 0}, mLastSeen{0, 0, 0};
    Vec3                    mMiss{0, 0, 0}; // how far it aims past the enemy: a unit vector scaled by the distance later
    bool                    mAtHead     = false;
    bool                    mPressed    = false; // the trigger
    bool                    mBlindly    = false; // in the last tick
    std::uint64_t           mNextPress  = 0;
    std::uint64_t           mRelease    = 0;
    int                     mPause      = 0; // ticks of the finger after it has let go
    double                  mHottest = 1, mCoolest = 0; // heat of the gun: lets go, and shoots on
    double                  mControl = 0; // the part of the spray it pulls down
    double                  mPull    = 0; // degrees
    Vec3                    mPlace{0, 0, 0}; // in the last tick
    int                     mStill      = 0; // ticks
    Vec3                    mEnemyPlace{0, 0, 0};
    double                  mCrosses    = 0; // blocks per tick, how fast the enemy moves across its view
    std::uint64_t           mHurtAt     = 0;
    std::uint64_t           mLostAt     = 0; // 0: not lately
    std::uint64_t           mStandsUp   = 0;
    std::uint64_t           mNextCrouch = 0;
    std::uint64_t           mAlarmEnd = 0, mNextAlarm = 0;
};

} // namespace xbf::game
