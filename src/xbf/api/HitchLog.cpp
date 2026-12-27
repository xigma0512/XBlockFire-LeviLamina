#include "xbf/api/HitchLog.h"

#include <format>
#include <utility>

namespace xbf {

void HitchLog::beginPass(double now) {
    mInPass    = true;
    mPassStart = mCounted = now;
    mTickMs    = 0;
    mGap.reset();
}

void HitchLog::beginTick(double now) {
    if (!mInPass) return;
    double before = now - mCounted;
    // Only before the first tick of a pass: the others follow at once.
    if (mLastTick && !mGap && now - *mLastTick > LATE_MS) mGap = Gap{now, now - *mLastTick, mBusy + before, mSlow, before};
    mLastTick = mCounted = now;
    mBusy = mSlow = 0;
}

void HitchLog::endTick(double now) {
    if (mInPass && mLastTick) mTickMs += now - *mLastTick;
}

std::optional<HitchLog::Line>
HitchLog::endPass(double now, work::Summary const& plugin, std::function<Hitch::Scene()> const& scene) {
    if (!mInPass) return std::nullopt;
    mInPass     = false;
    double ms   = now - mPassStart;
    bool   slow = ms > SLOW_MS;
    mBusy += now - mCounted;
    if (slow) mSlow += now - mCounted;

    bool late = mGap && mGap->ms - mGap->slow - (slow ? mGap->before : 0) > LATE_MS;

    if (slow || late) {
        auto current = scene();
        if (late) add({Hitch::Kind::LateTick, mGap->at, mGap->ms, mGap->busy, {}, current});
        if (slow) {
            Hitch hitch{Hitch::Kind::Slow, now, ms, mTickMs, plugin, current};
            for (auto* part : {&hitch.plugin.longest, &hitch.plugin.inner})
                if (part->ms < NAMED_MS) *part = {};
            add(std::move(hitch));
        }
        forgetOld(now);
    }

    if (!mWaiting || (mLastLine && now - *mLastLine < LINE_EVERY_MS)) return std::nullopt;
    mLastLine       = now;
    mWaiting->agoMs = now - mWaiting->hitch.at;
    return std::exchange(mWaiting, std::nullopt);
}

void HitchLog::add(Hitch hitch) {
    if (!mWaiting) mWaiting = Line{hitch};
    else {
        ++mWaiting->more;
        if (hitch.lost() > mWaiting->hitch.lost()) mWaiting->hitch = hitch;
    }
    mRecent.push_back(std::move(hitch));
}

void HitchLog::forgetOld(double now) {
    std::erase_if(mRecent, [&](Hitch const& hitch) { return now - hitch.at > KEPT_MS; });
}

std::vector<Hitch> const& HitchLog::recent(double now) {
    forgetOld(now);
    return mRecent;
}

std::string toLogText(HitchLog::Line const& line) {
    auto const& hitch = line.hitch;
    std::string text;
    if (hitch.kind == Hitch::Kind::LateTick) {
        text = std::format("Hitch: {:.1f} ms from one tick to the next, the main loop took {:.1f} of them", hitch.ms, hitch.busyMs);
    } else {
        text = std::format("Hitch: {:.1f} ms, level tick {:.1f}, plugin {:.1f}", hitch.ms, hitch.busyMs, hitch.plugin.ms);
        auto const& longest = hitch.plugin.longest;
        auto const& inner   = hitch.plugin.inner;
        if (longest.ms > 0) text += std::format(" (longest {} {:.1f}", work::name(longest.place), longest.ms);
        if (inner.ms > 0) text += std::format(", in it {} {:.1f}", work::name(inner.place), inner.ms);
        if (longest.ms > 0) text += ")";
    }
    auto const& scene = hitch.scene;
    text += std::format("; {} {}, {} players, {} bots", scene.match ? "match" : "no match", scene.phase, scene.players, scene.bots);
    if (line.agoMs >= 100) text += std::format("; {:.1f} s ago", line.agoMs / 1000);
    if (line.more > 0) text += std::format("; {} smaller ones since the last line", line.more);
    return text;
}

} // namespace xbf
