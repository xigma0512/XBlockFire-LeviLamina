#pragma once

#include "xbf/api/WorkTimer.h"

#include <functional>
#include <vector>

namespace xbf::game {

// Tracks Signal subscriptions so a module's shutdown() can unsubscribe them again.
//   mSubs.add(xbf::events::playerJoin(), [](Player& p) { ... });
class Subs {
public:
    template <class Sig, class Fn>
    void add(Sig& signal, Fn&& fn, work::Place place = work::Place::current()) {
        auto id = signal.subscribe(typename Sig::Fn(std::forward<Fn>(fn)), place);
        mUndo.push_back([&signal, id] { signal.unsubscribe(id); });
    }
    void clear() {
        for (auto& u : mUndo) u();
        mUndo.clear();
    }

private:
    std::vector<std::function<void()>> mUndo;
};

} // namespace xbf::game
