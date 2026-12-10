// LEGACY baseline application: the working flow built from the flawed classes.
// It produces the same quotes as the refactored service; the problems only appear when the
// change requests on page 14 of the proposal arrive.
#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>

#include "legacy/legacy_documents.h"
#include "legacy/legacy_jobs.h"
#include "legacy/legacy_pricing.h"
#include "legacy/legacy_queue.h"
#include "legacy/legacy_services.h"

namespace legacy {

class LegacyPrintShop {
public:
    struct Quote {
        int pages = 0;
        int copies = 0;
        bool laminate = false;
        bool bind = false;
        int subtotal = 0;
        int total = 0;
        std::string description;
    };

    Quote quote(const Upload& upload, int copies, bool laminate, bool bind, const Customer& customer) const;
    int submit(const Quote& quote, const Customer& customer);
    std::optional<int> processNext();
    void finish(int jobId, bool success);

    JobStatus statusOf(int jobId) const { return jobs_.at(jobId)->status; }
    std::size_t pendingCount() const { return queue_.pendingCount(); }
    const CustomerScreen& customerScreen() const { return customerScreen_; }
    const OperatorScreen& operatorScreen() const { return operatorScreen_; }
    const ActivityLog& activityLog() const { return activityLog_; }

private:
    CustomerScreen customerScreen_;
    OperatorScreen operatorScreen_;
    ActivityLog activityLog_;
    PrintQueue queue_;  // works only while every module happens to share this one member
    std::map<int, std::unique_ptr<PrintJob>> jobs_;
    int nextId_ = 1;
};

}  // namespace legacy
