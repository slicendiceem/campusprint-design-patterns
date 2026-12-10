#include "refactored/observers.h"

namespace campusprint {

void ActivityLog::update(const JobEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    entries_.push_back(event);
}

std::vector<JobEvent> ActivityLog::entries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_;
}

void EventFeed::publish(const std::string& channel, const JobEvent& event, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.push_back({nextSequence_++, channel, event.jobId, toString(event.previous), toString(event.status),
                       message, event.timestamp});
    while (events_.size() > capacity_) events_.pop_front();
}

std::vector<FeedEvent> EventFeed::since(long long sequence) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<FeedEvent> result;
    for (const auto& event : events_)
        if (event.sequence > sequence) result.push_back(event);
    return result;
}

long long EventFeed::latestSequence() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return nextSequence_ - 1;
}

void OperatorViewPublisher::update(const JobEvent& event) {
    feed_.publish("operator", event,
                  "Job #" + std::to_string(event.jobId) + ": " + toString(event.previous) + " -> " +
                      toString(event.status));
}

void CustomerViewPublisher::update(const JobEvent& event) {
    feed_.publish("customer:" + ownerOf_(event.jobId), event,
                  "Your job #" + std::to_string(event.jobId) + " is now " + toString(event.status));
}

void DashboardObserver::update(const JobEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    ++counts_.eventsReceived;
    if (event.status == JobStatus::Printing) {
        ++counts_.started;
        ++counts_.printingNow;
    }
    if (event.previous == JobStatus::Printing) --counts_.printingNow;
    if (event.status == JobStatus::Completed) ++counts_.completed;
    if (event.status == JobStatus::Failed) ++counts_.failed;
}

DashboardObserver::Snapshot DashboardObserver::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return counts_;
}

}  // namespace campusprint
