// Test doubles shared by several test files.
#pragma once

#include <deque>
#include <mutex>
#include <optional>
#include <vector>

#include "refactored/jobs.h"
#include "refactored/queue.h"

// A non-singleton JobQueue so service tests never touch PrintQueue::instance().
class LocalQueue : public campusprint::JobQueue {
public:
    void enqueue(int jobId) override { jobs_.push_back(jobId); }
    std::optional<int> takeNext() override {
        if (jobs_.empty()) return std::nullopt;
        const int id = jobs_.front();
        jobs_.pop_front();
        return id;
    }
    std::size_t pendingCount() const override { return jobs_.size(); }
    std::vector<int> pendingIds() const override { return {jobs_.begin(), jobs_.end()}; }

private:
    std::deque<int> jobs_;
};

// Records every event it receives.
class RecordingObserver : public campusprint::JobObserver {
public:
    void update(const campusprint::JobEvent& event) override { events.push_back(event); }
    std::vector<campusprint::JobEvent> events;
};

// Empties the process-wide queue so singleton tests start from a known state.
inline void drainSharedQueue() {
    while (campusprint::PrintQueue::instance().takeNext()) {
    }
}
