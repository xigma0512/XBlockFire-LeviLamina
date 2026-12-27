#pragma once

#include "xbf/api/WorkTimer.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace xbf {

// Finds the moments at which the server held everybody up. It is told about every pass of the server's main loop and
// about the level ticks inside it; all times are milliseconds of one steady clock. Performance.cpp feeds it.
struct Hitch {
    enum class Kind {
        Slow,    // one pass took too long
        LateTick // a tick came late although no pass took long: the thread waited or did something else
    };
    struct Scene { // what went on
        bool        match = false;
        std::string phase;
        int         players = 0, bots = 0;
    };

    Kind          kind = Kind::Slow;
    double        at   = 0; // when it was over
    double        ms   = 0; // Slow: the pass. LateTick: from the tick before to this one
    double        busyMs = 0; // Slow: in level ticks. LateTick: in the passes between the two ticks
    work::Summary plugin;     // Slow only; without the pieces that did not matter
    Scene         scene;

    static constexpr double TICK_MS = 50;
    // How much longer than usual it took: what makes the two kinds comparable.
    [[nodiscard]] double lost() const { return kind == Kind::LateTick ? ms - TICK_MS : ms; }
};

class HitchLog {
public:
    static constexpr double SLOW_MS       = 25;
    static constexpr double LATE_MS       = 75; // ticks come every 50 ms, some 10 ms sooner or later
    static constexpr double LINE_EVERY_MS = 1000;
    static constexpr double KEPT_MS       = 20'000;
    static constexpr double NAMED_MS      = 1; // shorter pieces of the plugin's work are not worth a name

    struct Line {
        Hitch  hitch;     // the worst one since the last line
        int    more  = 0; // the others since then
        double agoMs = 0;
    };

    void beginPass(double now);
    void beginTick(double now); // ignored outside of a pass
    void endTick(double now);
    // What to write to the log now, if anything. `scene` is only asked when there was a hitch.
    std::optional<Line> endPass(double now, work::Summary const& plugin, std::function<Hitch::Scene()> const& scene);

    // Those of the last KEPT_MS, the oldest first.
    std::vector<Hitch> const& recent(double now);

private:
    void add(Hitch hitch);
    void forgetOld(double now);

    bool                  mInPass    = false;
    double                mPassStart = 0;
    double                mTickMs    = 0; // in this pass
    std::optional<double> mLastTick;      // when it began
    double                mCounted = 0;   // up to here the time is part of mBusy and mSlow
    double                mBusy    = 0;   // in passes since the last tick began
    double                mSlow    = 0;   // of that, in slow ones: they have their own hitch
    struct Gap { // before a tick in this pass
        double at, ms;
        double busy;   // of it in passes
        double slow;   // of it in slow passes that are over
        double before; // of it in this pass, which may turn out to be slow
    };
    std::optional<Gap> mGap; // when it was long

    std::vector<Hitch>    mRecent;
    std::optional<Line>   mWaiting; // for the next line
    std::optional<double> mLastLine;
};

// In English, like the rest of the log.
std::string toLogText(HitchLog::Line const& line);

} // namespace xbf
