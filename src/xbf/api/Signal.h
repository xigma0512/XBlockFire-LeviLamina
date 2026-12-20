#pragma once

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

    SubscriptionId subscribe(Fn fn) {
        auto id = ++mNextId;
        mListeners.push_back(std::make_shared<Entry>(Entry{id, std::move(fn), true}));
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
            if (e->alive) e->fn(args...);
        }
    }

    [[nodiscard]] bool empty() const { return mListeners.empty(); }

private:
    struct Entry {
        SubscriptionId id;
        Fn             fn;
        bool           alive;
    };
    std::vector<std::shared_ptr<Entry>> mListeners;
    SubscriptionId                      mNextId = 0;
};

} // namespace xbf
