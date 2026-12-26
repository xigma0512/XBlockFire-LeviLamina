#pragma once

#include <deque>
#include <optional>

class Player;

// Prototype, recoil mode "view": every shot turns the player's view up, and afterwards it comes back by what the player has not
// pulled down.
//
// The server can only tell the client which pitch to have (turnView()), and knows the client's own only from its inputs, which
// are a ping old when the answer arrives: whatever the mouse did in between is undone, until the next kick.
namespace xbf::game::ViewKick {

// The bookkeeping for one player: what has been sent, what of it the client shows, and what is left to give back. All angles
// in degrees, up is positive; times in ms.
class Ledger {
public:
    struct Report {
        double moved   = 0; // by the player
        int    arrived = 0; // packets this input shows for the first time
        int    lost    = 0; // packets that never showed
    };
    // The client reports where it looks. A packet has arrived when that fits what it said better than the last input.
    Report input(double now, double up, double ping);

    // A shot that lifts the view by `rise`. Returns where the client has to look, nullopt: no packet. `sentAt`: when that is
    // going to be sent.
    std::optional<double> shot(double now, double rise, double sentAt);
    // The next step on the way back, when it is time for one.
    std::optional<double> comeBack(double now, double sentAt);
    [[nodiscard]] double left() const { return mLeft; } // of the kicks the client has shown
    [[nodiscard]] bool   busy(double now) const;        // or was, a moment ago

private:
    struct Packet {
        double sentAt;
        double up;     // where the client has to look
        double change; // compared with the packets before
    };
    std::optional<double> send(double from, double change, double sentAt);
    [[nodiscard]] bool    kicksUnseen() const;
    [[nodiscard]] double  expected() const; // of the client, when it has got everything

    std::optional<double> mUp;     // of the newest input
    std::deque<Packet>    mUnseen; // sent, but no input shows them yet
    // Where the player wants to look, by every movement of the mouse, and how much of that are kicks they have not pulled
    // down. The next kick starts from there: so it brings back what the last one has undone.
    double                mAim      = 0;
    double                mKicks    = 0;
    double                mLeft     = 0; // what the client shows above the place without the kicks
    double                mLastShot = -1e9;
    int                   mSteps    = 0; // left on the way back
    double                mNextStep = 0;
    double                mStepMs   = 0;
    double                mPace     = 0; // of the mouse, by the last input
    double                mDrift    = 0; // by the player since the way back began
};

void init();
void shutdown();

// Lifts the view for a shot. Returns the pitch the client is told, nullopt: none. Not for bots and the dead.
std::optional<double> shot(Player& shooter, double rise);

} // namespace xbf::game::ViewKick
