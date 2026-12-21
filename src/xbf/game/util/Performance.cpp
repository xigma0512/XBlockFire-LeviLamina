#include "xbf/game/util/Performance.h"

#include "xbf/api/Scheduler.h"

#include "ll/api/memory/Hook.h"
#include "mc/world/level/Level.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <numeric>

namespace xbf::game::Performance {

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

double nowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
} // namespace

LL_AUTO_TYPE_INSTANCE_HOOK(XbfLevelTickHook, HookPriority::Highest, Level, &Level::$tick, void) {
    double start = nowMs();
    origin();
    gDuration.add(nowMs() - start);
}

void init() {
    gLastMs = nowMs();
    gTask   = scheduler().runInterval([] {
        double now = nowMs();
        gInterval.add(now - gLastMs);
        gLastMs = now;
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gInterval.clear();
}

double tps() {
    double interval = gInterval.get();
    return interval > 0 ? std::min(20.0, 1000.0 / interval) : 20.0;
}

double mspt() { return gDuration.get(); }

} // namespace xbf::game::Performance
