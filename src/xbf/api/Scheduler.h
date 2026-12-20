#pragma once

#include <cstdint>
#include <functional>
#include <map>

namespace xbf {

using TaskId = std::uint64_t;
constexpr TaskId kNoTask = 0;

// Tick scheduler mirroring the Script API `system` helpers. Driven once per server level tick.
//  - run(fn)                 : runs on the next tick.
//  - runTimeout(fn, n)       : runs once after n ticks (n <= 0 behaves like run).
//  - runInterval(fn, n = 1)  : runs every n ticks, first run after n ticks.
//  - clearRun(id)            : cancels a pending/repeating task (safe from inside callbacks).
class Scheduler {
public:
    static Scheduler& get();

    [[nodiscard]] std::uint64_t currentTick() const { return mTick; }

    TaskId run(std::function<void()> fn);
    TaskId runTimeout(std::function<void()> fn, int ticks);
    TaskId runInterval(std::function<void()> fn, int period = 1);
    void   clearRun(TaskId id);
    [[nodiscard]] bool isActive(TaskId id) const;

    // Internal: advance one tick and execute due tasks.
    void tick();
    void clearAll();

private:
    struct Task {
        std::function<void()> fn;
        std::uint64_t         nextTick;
        int                   period; // 0 = one shot
    };
    std::uint64_t          mTick   = 0;
    TaskId                 mNextId = 0;
    std::map<TaskId, Task> mTasks;
};

inline Scheduler& scheduler() { return Scheduler::get(); }

} // namespace xbf
