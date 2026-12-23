#include "xbf/api/Scheduler.h"

#include <vector>

namespace xbf {

Scheduler& Scheduler::get() {
    static Scheduler instance;
    return instance;
}

TaskId Scheduler::run(std::function<void()> fn) { return runTimeout(std::move(fn), 1); }

TaskId Scheduler::runTimeout(std::function<void()> fn, int ticks) {
    if (ticks < 1) ticks = 1;
    auto id    = ++mNextId;
    mTasks[id] = Task{std::make_shared<std::function<void()>>(std::move(fn)), mTick + static_cast<std::uint64_t>(ticks), 0};
    return id;
}

TaskId Scheduler::runInterval(std::function<void()> fn, int period) {
    if (period < 1) period = 1;
    auto id    = ++mNextId;
    mTasks[id] = Task{std::make_shared<std::function<void()>>(std::move(fn)), mTick + static_cast<std::uint64_t>(period), period};
    return id;
}

void Scheduler::clearRun(TaskId id) {
    if (id != kNoTask) mTasks.erase(id);
}

void Scheduler::tick() {
    ++mTick;
    std::vector<TaskId> due;
    for (auto& [id, task] : mTasks) {
        if (task.nextTick <= mTick) due.push_back(id);
    }
    for (auto id : due) {
        auto it = mTasks.find(id);
        if (it == mTasks.end()) continue; // cancelled by an earlier task this tick
        auto fn = it->second.fn; // keeps the function alive: the task may cancel itself
        if (it->second.period > 0) it->second.nextTick = mTick + static_cast<std::uint64_t>(it->second.period);
        else mTasks.erase(it);
        (*fn)();
    }
}

void Scheduler::clearAll() { mTasks.clear(); }

} // namespace xbf
