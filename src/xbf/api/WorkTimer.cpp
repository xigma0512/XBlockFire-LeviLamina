#include "xbf/api/WorkTimer.h"

#include "xbf/api/PreciseClock.h"

#include <algorithm>

namespace xbf::work {

namespace {
Summary gSummary;
Timer*  gCurrent = nullptr;
} // namespace

void           reset() { gSummary = {}; }
Summary const& sinceReset() { return gSummary; }

std::string name(Place const& place) {
    std::string file = place.file_name();
    std::ranges::replace(file, '\\', '/');
    if (auto name = file.rfind('/'); name != std::string::npos && name > 0) {
        if (auto folder = file.rfind('/', name - 1); folder != std::string::npos) file.erase(0, folder + 1);
    }
    return file + ":" + std::to_string(place.line());
}

Timer::Timer(Place place) : mOuter(gCurrent), mPlace(place), mStart(preciseClock::steadyMs()) { gCurrent = this; }

Timer::~Timer() {
    double ms = preciseClock::steadyMs() - mStart;
    gCurrent  = mOuter;
    Part own{mPlace, ms - mInside};
    if (mOuter) {
        mOuter->mInside += ms;
        Part const& worst = own.ms > mWorst.ms ? own : mWorst;
        if (worst.ms > mOuter->mWorst.ms) mOuter->mWorst = worst;
        return;
    }
    gSummary.ms += ms;
    if (ms <= gSummary.longest.ms) return;
    gSummary.longest = {mPlace, ms};
    gSummary.inner   = own.ms >= mWorst.ms ? Part{} : mWorst;
}

} // namespace xbf::work
