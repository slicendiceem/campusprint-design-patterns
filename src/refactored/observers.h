// Concrete observers of PrintJob status changes.
//
// For the web UI, the browser is not a C++ object. The view publishers are C++ objects that put
// events into an EventFeed (an outbox); browsers poll the feed over HTTP and show what arrives.
#pragma once

#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "refactored/jobs.h"

namespace campusprint {

// Status history for every subscribed job (doubles as the "status event" record: job, previous,
// new status, timestamp).
class ActivityLog : public JobObserver {
public:
    void update(const JobEvent& event) override;
    std::vector<JobEvent> entries() const;

private:
    mutable std::mutex mutex_;
    std::vector<JobEvent> entries_;
};

struct FeedEvent {
    long long sequence;
    std::string channel;  // "operator", "customer:<id>"
    int jobId;
    std::string previous;
    std::string status;
    std::string message;
    std::string timestamp;
};

// Thread-safe outbox the view publishers write to and the HTTP layer reads from.
class EventFeed {
public:
    explicit EventFeed(std::size_t capacity = 500) : capacity_(capacity) {}
    void publish(const std::string& channel, const JobEvent& event, const std::string& message);
    std::vector<FeedEvent> since(long long sequence) const;
    long long latestSequence() const;

private:
    mutable std::mutex mutex_;
    std::deque<FeedEvent> events_;
    long long nextSequence_ = 1;
    std::size_t capacity_;
};

class OperatorViewPublisher : public JobObserver {
public:
    explicit OperatorViewPublisher(EventFeed& feed) : feed_(feed) {}
    void update(const JobEvent& event) override;

private:
    EventFeed& feed_;
};

class CustomerViewPublisher : public JobObserver {
public:
    using OwnerLookup = std::function<std::string(int jobId)>;
    CustomerViewPublisher(EventFeed& feed, OwnerLookup ownerOf) : feed_(feed), ownerOf_(std::move(ownerOf)) {}
    void update(const JobEvent& event) override;

private:
    EventFeed& feed_;
    OwnerLookup ownerOf_;
};

// Change request: a new dashboard consumer. It implements JobObserver and is registered with
// jobs; PrintJob itself did not change.
class DashboardObserver : public JobObserver {
public:
    struct Snapshot {
        int eventsReceived = 0;
        int started = 0;
        int completed = 0;
        int failed = 0;
        int printingNow = 0;
    };

    void update(const JobEvent& event) override;
    Snapshot snapshot() const;

private:
    mutable std::mutex mutex_;
    Snapshot counts_;
};

}  // namespace campusprint
