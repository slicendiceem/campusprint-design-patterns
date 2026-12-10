// Application service: the one place where the five patterns meet (proposal, page 13).
//   Factory Method prepares the document; Decorator assembles extras; Strategy prices the result;
//   Singleton supplies the queue (injected as JobQueue&); Observer reports status changes.
//
// Every rule is enforced here or below, never in the UI. Not internally synchronised: the HTTP
// layer serialises calls on one mutex, matching the proposal's single backend event thread.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "refactored/documents.h"
#include "refactored/extras.h"
#include "refactored/jobs.h"
#include "refactored/observers.h"
#include "refactored/pricing_registry.h"
#include "refactored/queue.h"
#include "refactored/repository.h"

namespace campusprint {

struct Customer {
    std::string id;
    std::string name;
    CustomerCategory category;  // trusted account record, never taken from the request
};

struct Operator {
    std::string id;
    std::string name;
};

struct QuoteOptions {
    int copies = 1;
    std::vector<std::string> extras;
};

struct JobView {
    int id = 0;
    std::string customerId;
    std::string customerName;
    std::string documentName;
    std::string description;
    int pages = 0;
    int copies = 0;
    Money subtotal = 0;
    Money total = 0;
    std::string pricingName;
    JobStatus status = JobStatus::Queued;
    std::string submittedAt;
    std::vector<std::string> subscribers;  // keys of the observers attached to this job
};

struct SubscriberInfo {
    std::string key;
    std::string label;
    std::string className;
};

class CampusPrintService {
public:
    CampusPrintService(JobQueue& queue, EventFeed& feed);

    const std::vector<Customer>& customers() const { return customers_; }
    const Customer& customer(const std::string& id) const;  // throws NotFoundError
    const std::vector<Operator>& operators() const { return operators_; }
    bool isCustomer(const std::string& id) const;
    bool isOperator(const std::string& id) const;

    // Ownership is enforced here: a customer can only quote their own documents and submit
    // their own quotes (ForbiddenError otherwise).
    DocumentRecord prepareDocument(const Upload& upload, const std::string& ownerId);
    QuoteRecord createQuote(int documentId, const std::string& customerId, const QuoteOptions& options);
    JobView submitJob(int quoteId, const std::string& customerId);
    JobView job(int jobId) const;
    std::vector<JobView> listJobs(const std::string& customerId) const;
    std::vector<JobView> listAllJobs() const;
    std::vector<JobView> listPendingJobs() const;   // queue order
    std::optional<JobView> processNextJob();         // Queued -> Printing; nullopt when the queue is empty
    JobView finishJob(int jobId, JobStatus outcome);  // Printing -> Completed | Failed
    std::optional<int> printingJobId() const { return printing_; }

    // The job's customer controls "customer-view" (their notifications); the operator controls
    // the print-room consumers. Anyone else gets ForbiddenError.
    void subscribeToJob(int jobId, const std::string& subscriberKey, const std::string& actorId);
    void unsubscribeFromJob(int jobId, const std::string& subscriberKey, const std::string& actorId);
    std::vector<SubscriberInfo> subscribers() const;

    void assignPricing(CustomerCategory category, const std::string& strategyKey);
    const PricingRegistry& pricing() const { return pricing_; }
    const ExtrasCatalog& extras() const { return extras_; }
    const WorkflowRegistry& workflows() const { return workflows_; }

    std::vector<JobEvent> activity() const { return activityLog_->entries(); }
    DashboardObserver::Snapshot dashboard() const { return dashboard_->snapshot(); }

private:
    JobView view(const JobRecord& record) const;
    const std::shared_ptr<JobObserver>& subscriber(const std::string& key) const;  // throws invalid_argument
    const std::shared_ptr<JobObserver>& authorisedSubscriber(const JobRecord& record, const std::string& key,
                                                             const std::string& actorId) const;

    JobQueue& queue_;
    InMemoryRepository repository_;
    PricingRegistry pricing_;
    ExtrasCatalog extras_;
    WorkflowRegistry workflows_ = WorkflowRegistry::withDefaultWorkflows();
    std::vector<Customer> customers_;
    std::vector<Operator> operators_{{"OP-01", "Print room operator"}};

    // The application owns every observer; jobs only hold weak references.
    std::shared_ptr<ActivityLog> activityLog_;
    std::shared_ptr<DashboardObserver> dashboard_;
    std::vector<std::pair<SubscriberInfo, std::shared_ptr<JobObserver>>> subscribers_;

    std::optional<int> printing_;  // one worker prints sequentially
};

}  // namespace campusprint
