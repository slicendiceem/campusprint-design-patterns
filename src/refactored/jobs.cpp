#include "refactored/jobs.h"

#include <algorithm>
#include <stdexcept>

#include "common/clock.h"

namespace campusprint {

std::string toString(JobStatus status) {
    switch (status) {
        case JobStatus::Queued: return "Queued";
        case JobStatus::Printing: return "Printing";
        case JobStatus::Completed: return "Completed";
        case JobStatus::Failed: return "Failed";
    }
    return "Queued";
}

std::optional<JobStatus> parseStatus(const std::string& text) {
    for (const JobStatus status : {JobStatus::Queued, JobStatus::Printing, JobStatus::Completed, JobStatus::Failed}) {
        if (toString(status) == text) return status;
    }
    return std::nullopt;
}

std::ostream& operator<<(std::ostream& out, JobStatus status) {
    return out << toString(status);
}

bool PrintJob::allows(JobStatus next) const {
    return (status_ == JobStatus::Queued && next == JobStatus::Printing) ||
           (status_ == JobStatus::Printing && (next == JobStatus::Completed || next == JobStatus::Failed));
}

void PrintJob::subscribe(const std::shared_ptr<JobObserver>& observer) {
    if (!observer) throw std::invalid_argument("Observer is required");
    for (const auto& weak : observers)
        if (weak.lock() == observer) return;
    observers.push_back(observer);
}

void PrintJob::unsubscribe(const std::shared_ptr<JobObserver>& observer) {
    std::erase_if(observers, [&](const auto& weak) {
        auto current = weak.lock();
        return !current || current == observer;
    });
}

bool PrintJob::isSubscribed(const std::shared_ptr<JobObserver>& observer) const {
    return std::any_of(observers.begin(), observers.end(),
                       [&](const auto& weak) { return observer && weak.lock() == observer; });
}

std::size_t PrintJob::observerCount() const {
    return static_cast<std::size_t>(
        std::count_if(observers.begin(), observers.end(), [](const auto& weak) { return !weak.expired(); }));
}

void PrintJob::changeStatus(JobStatus next) {
    if (!allows(next)) {
        throw std::logic_error("Invalid status transition for job #" + std::to_string(jobId) + ": " +
                               toString(status_) + " -> " + toString(next));
    }
    const JobStatus previous = status_;
    status_ = next;
    const JobEvent event{jobId, previous, status_, clockutil::timestamp()};
    std::vector<std::shared_ptr<JobObserver>> listeners;
    for (const auto& weak : observers)
        if (auto observer = weak.lock()) listeners.push_back(observer);
    for (const auto& observer : listeners) observer->update(event);
}

}  // namespace campusprint
