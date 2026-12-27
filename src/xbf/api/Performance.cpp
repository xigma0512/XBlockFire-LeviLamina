#include "xbf/api/Performance.h"

#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"

#include "ll/api/io/Logger.h"
#include "ll/api/memory/Hook.h"
#include "mc/world/level/Level.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <utility>

namespace xbf::Performance {

namespace {
class RollingAverage {
public:
    void add(double sample) {
        mSamples[mNext] = sample;
        mNext           = (mNext + 1) % mSamples.size();
        mCount          = std::min(mCount + 1, mSamples.size());
    }
    [[nodiscard]] double get() const {
        return mCount ? std::accumulate(mSamples.begin(), mSamples.begin() + mCount, 0.0) / (double)mCount : 0.0;
    }
    void clear() { mNext = mCount = 0; }

private:
    std::array<double, 20> mSamples{};
    size_t                 mNext  = 0;
    size_t                 mCount = 0;
};

RollingAverage gInterval; // ms from one tick to the next
RollingAverage gDuration; // ms spent in the level tick
TaskId         gTask   = kNoTask;
double         gLastMs = 0;

HitchLog                      gHitches;
std::function<Hitch::Scene()> gScene; // empty before init() and after shutdown()
} // namespace

LL_AUTO_TYPE_INSTANCE_HOOK(XbfLevelTickHook, HookPriority::Highest, Level, &Level::$tick, void) {
    double start = preciseClock::steadyMs();
    gHitches.beginTick(start);
    origin();
    double end = preciseClock::steadyMs();
    gHitches.endTick(end);
    gDuration.add(end - start);
}

void init(std::function<Hitch::Scene()> scene) {
    gHitches = {};
    gScene   = std::move(scene);
    gLastMs  = preciseClock::steadyMs();
    gTask    = scheduler().runInterval([] {
        double now = preciseClock::steadyMs();
        gInterval.add(now - gLastMs);
        gLastMs = now;
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gInterval.clear();
    gScene   = nullptr;
    gHitches = {};
}

void beginPass() {
    if (!gScene) return;
    work::reset();
    gHitches.beginPass(preciseClock::steadyMs());
}

void endPass() {
    if (!gScene) return;
    if (auto line = gHitches.endPass(preciseClock::steadyMs(), work::sinceReset(), gScene)) logger().warn("{}", toLogText(*line));
}

std::vector<Hitch> recentHitches() {
    double now    = preciseClock::steadyMs();
    auto   recent = gHitches.recent(now);
    for (auto& hitch : recent) hitch.at = now - hitch.at;
    return recent;
}

double tps() {
    double interval = gInterval.get();
    return interval > 0 ? std::min(20.0, 1000.0 / interval) : 20.0;
}

double mspt() { return gDuration.get(); }

} // namespace xbf::Performance
