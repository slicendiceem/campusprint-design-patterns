// OBSERVER PATTERN
//   Subject:            PrintJob
//   Observer interface: JobObserver
//   Concrete observers: ActivityLog, CustomerViewPublisher, OperatorViewPublisher (observers.h)
//                       DashboardObserver (change-request extension)
//
// The application owns observers through shared_ptr; a job holds weak_ptr so a closed view is
// never kept alive. Notification iterates over a snapshot so subscription changes during a
// callback cannot invalidate the loop. Status validation is a business rule, separate from the
// pattern: Queued -> Printing, Printing -> Completed | Failed.
#pragma once

#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace campusprint {

enum class JobStatus { Queued, Printing, Completed, Failed };

std::string toString(JobStatus status);
std::optional<JobStatus> parseStatus(const std::string& text);
std::ostream& operator<<(std::ostream& out, JobStatus status);

struct JobEvent {
    int jobId;
    JobStatus previous;
    JobStatus status;
    std::string timestamp;
};

class JobObserver {
public:
    virtual ~JobObserver() = default;
    virtual void update(const JobEvent& event) = 0;
};

class PrintJob {
    int jobId;
    JobStatus status_ = JobStatus::Queued;
    std::vector<std::weak_ptr<JobObserver>> observers;

    bool allows(JobStatus next) const;

public:
    explicit PrintJob(int id) : jobId(id) {}
    int id() const { return jobId; }
    JobStatus status() const { return status_; }

    void subscribe(const std::shared_ptr<JobObserver>& observer);
    void unsubscribe(const std::shared_ptr<JobObserver>& observer);
    bool isSubscribed(const std::shared_ptr<JobObserver>& observer) const;
    std::size_t observerCount() const;  // live observers only

    void changeStatus(JobStatus next);  // throws std::logic_error on an invalid transition
};

}  // namespace campusprint
