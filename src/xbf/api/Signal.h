#pragma once

#include "xbf/api/WorkTimer.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace xbf {

using SubscriptionId = std::uint64_t;

// Synchronous typed signal. Listeners run in subscription order on the server thread.
// Subscribing/unsubscribing while emitting is safe (emit iterates a snapshot).
template <class... Args>
class Signal {
public:
    using Fn = std::function<void(Args...)>;

    // `place` names the listener in the hitch log.
    SubscriptionId subscribe(Fn fn, work::Place place = work::Place::current()) {
        auto id = ++mNextId;
        mListeners.push_back(std::make_shared<Entry>(Entry{id, std::move(fn), true, place}));
        return id;
    }

    void unsubscribe(SubscriptionId id) {
        for (auto it = mListeners.begin(); it != mListeners.end(); ++it) {
            if ((*it)->id == id) {
                (*it)->alive = false;
                mListeners.erase(it);
                return;
            }
        }
    }

    void emit(Args... args) {
        auto snapshot = mListeners;
        for (auto& e : snapshot) {
            if (!e->alive) continue;
            work::Timer timer(e->place);
            e->fn(args...);
        }
    }

private:
    struct Entry {
        SubscriptionId id;
        Fn             fn;
        bool           alive;
        work::Place    place;
    };
    std::vector<std::shared_ptr<Entry>> mListeners;
    SubscriptionId                      mNextId = 0;
};

} // namespace xbf
