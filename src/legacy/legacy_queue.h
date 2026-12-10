// LEGACY (deliberately flawed) - an ordinary class that any module can instantiate.
//
// Problem: the customer module and the operator module each create their own PrintQueue.
// A job submitted to one object is invisible to the other. There is no locking either.
// Fixed by the Singleton pattern (refactored/queue.h).
#pragma once

#include <cstddef>
#include <optional>
#include <queue>

namespace legacy {

class PrintQueue {
public:
    void enqueue(int jobId) { jobs.push(jobId); }
    std::optional<int> takeNext() {
        if (jobs.empty()) return std::nullopt;
        const int id = jobs.front();
        jobs.pop();
        return id;
    }
    std::size_t pendingCount() const { return jobs.size(); }

    std::queue<int> jobs;
};

}  // namespace legacy
