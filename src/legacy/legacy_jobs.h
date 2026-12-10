// LEGACY (deliberately flawed) - PrintJob directly knows every screen and logging component.
//
// Problem: adding another status consumer (e.g. a dashboard) means editing PrintJob's fields,
// constructor and changeStatus(), and every place that constructs a PrintJob.
// Fixed by the Observer pattern (refactored/jobs.h).
#pragma once

#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace legacy {

enum class JobStatus { Queued, Printing, Completed, Failed };

inline std::string toString(JobStatus status) {
    switch (status) {
        case JobStatus::Queued: return "Queued";
        case JobStatus::Printing: return "Printing";
        case JobStatus::Completed: return "Completed";
        case JobStatus::Failed: return "Failed";
    }
    return "Queued";
}

inline std::ostream& operator<<(std::ostream& out, JobStatus status) {
    return out << toString(status);
}

class CustomerScreen {
public:
    void update(int id, JobStatus status) { lines.push_back("[CustomerScreen] job #" + std::to_string(id) + " is " + toString(status)); }
    std::vector<std::string> lines;
};

class OperatorScreen {
public:
    void update(int id, JobStatus status) { lines.push_back("[OperatorScreen] job #" + std::to_string(id) + " is " + toString(status)); }
    std::vector<std::string> lines;
};

class ActivityLog {
public:
    void update(int id, JobStatus status) { lines.push_back("[ActivityLog] job #" + std::to_string(id) + " -> " + toString(status)); }
    std::vector<std::string> lines;
};

class PrintJob {
public:
    PrintJob(int jobId, CustomerScreen& c, OperatorScreen& o, ActivityLog& a)
        : id(jobId), customerScreen(c), operatorScreen(o), activityLog(a) {}

    void changeStatus(JobStatus next) {
        const bool valid = (status == JobStatus::Queued && next == JobStatus::Printing) ||
                           (status == JobStatus::Printing && (next == JobStatus::Completed || next == JobStatus::Failed));
        if (!valid) throw std::logic_error("Invalid status transition");
        status = next;
        customerScreen.update(id, status);
        operatorScreen.update(id, status);
        activityLog.update(id, status);
        // A new consumer means a new field, a new constructor parameter and a new line here.
    }

    int id;
    JobStatus status = JobStatus::Queued;

private:
    CustomerScreen& customerScreen;
    OperatorScreen& operatorScreen;
    ActivityLog& activityLog;
};

}  // namespace legacy
