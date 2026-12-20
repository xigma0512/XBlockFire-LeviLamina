#include "xbf/game/util/Performance.h"

#include "xbf/api/Scheduler.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <numeric>

namespace xbf::game::Performance {

namespace {
constexpr size_t kSampleSize = 20;

double         gTps  = 20;
double         gMspt = 0;
std::deque<double> gSamples;
TaskId         gTask = kNoTask;

double nowMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
double gLastMs = 0;
} // namespace

void init() {
    gLastMs = nowMs();
    gTask   = scheduler().runInterval(
        [] {
            double now      = nowMs();
            double tickTime = now - gLastMs;
            gLastMs         = now;

            gSamples.push_back(tickTime);
            if (gSamples.size() > kSampleSize) gSamples.pop_front();

            double avg = std::accumulate(gSamples.begin(), gSamples.end(), 0.0) / (double)gSamples.size();
            gMspt      = avg;
            gTps       = avg > 0 ? std::min(20.0, 1000.0 / avg) : 20.0;
        },
        1
    );
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSamples.clear();
}

double tps() { return gTps; }
double mspt() { return gMspt; }

} // namespace xbf::game::Performance
