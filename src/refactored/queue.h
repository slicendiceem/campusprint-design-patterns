// SINGLETON PATTERN
//   PrintQueue::instance() returns the one queue manager in this backend process.
//   Copy and move are disabled, initialization is lazy (C++11 local static is thread-safe),
//   and every queue operation is protected by a mutex.
//
// Services depend on the JobQueue interface and receive the queue by reference, so tests can
// inject a local queue; startup passes PrintQueue::instance().
#pragma once

#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>
#include <vector>

namespace campusprint {

class JobQueue {
public:
    virtual ~JobQueue() = default;
    virtual void enqueue(int jobId) = 0;
    virtual std::optional<int> takeNext() = 0;
    virtual std::size_t pendingCount() const = 0;
    virtual std::vector<int> pendingIds() const = 0;  // front first
};

class PrintQueue final : public JobQueue {
    std::queue<int> jobs;
    mutable std::mutex mutex;
    PrintQueue() = default;
    ~PrintQueue() override = default;

public:
    PrintQueue(const PrintQueue&) = delete;
    PrintQueue& operator=(const PrintQueue&) = delete;
    PrintQueue(PrintQueue&&) = delete;
    PrintQueue& operator=(PrintQueue&&) = delete;

    static PrintQueue& instance() {
        static PrintQueue queue;
        return queue;
    }

    void enqueue(int jobId) override {
        std::lock_guard<std::mutex> lock(mutex);
        jobs.push(jobId);
    }

    std::optional<int> takeNext() override {
        std::lock_guard<std::mutex> lock(mutex);
        if (jobs.empty()) return std::nullopt;
        int jobId = jobs.front();
        jobs.pop();
        return jobId;
    }

    std::size_t pendingCount() const override {
        std::lock_guard<std::mutex> lock(mutex);
        return jobs.size();
    }

    std::vector<int> pendingIds() const override {
        std::lock_guard<std::mutex> lock(mutex);
        std::queue<int> copy = jobs;
        std::vector<int> ids;
        while (!copy.empty()) {
            ids.push_back(copy.front());
            copy.pop();
        }
        return ids;
    }
};

}  // namespace campusprint
