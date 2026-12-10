#include "refactored/campus_print_service.h"

#include <stdexcept>

#include "common/clock.h"
#include "refactored/errors.h"

namespace campusprint {

namespace {
std::string withSeparators(Money amount) {
    std::string digits = std::to_string(amount);
    for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
    return digits;
}
}  // namespace

CampusPrintService::CampusPrintService(JobQueue& queue, EventFeed& feed)
    : queue_(queue),
      customers_{
          {"S-1001", "Mariam Adel", CustomerCategory::Student},
          {"S-1002", "Omar Khaled", CustomerCategory::Student},
          {"T-2001", "Dr. Hany Fathy", CustomerCategory::Staff},
          {"V-3001", "Guest visitor", CustomerCategory::Standard},
      },
      activityLog_(std::make_shared<ActivityLog>()),
      dashboard_(std::make_shared<DashboardObserver>()) {
    auto ownerOf = [this](int jobId) {
        return repository_.hasJob(jobId) ? repository_.job(jobId).quote.customerId : std::string("unknown");
    };
    subscribers_.push_back({{"activity-log", "Activity log", "ActivityLog"}, activityLog_});
    subscribers_.push_back(
        {{"customer-view", "Customer view", "CustomerViewPublisher"}, std::make_shared<CustomerViewPublisher>(feed, ownerOf)});
    subscribers_.push_back(
        {{"operator-view", "Operator view", "OperatorViewPublisher"}, std::make_shared<OperatorViewPublisher>(feed)});
    // Change request: the dashboard is one more registration; PrintJob is untouched.
    subscribers_.push_back({{"dashboard", "Dashboard", "DashboardObserver"}, dashboard_});
}

const Customer& CampusPrintService::customer(const std::string& id) const {
    for (const auto& c : customers_)
        if (c.id == id) return c;
    throw NotFoundError("Unknown customer '" + id + "'");
}

bool CampusPrintService::isCustomer(const std::string& id) const {
    for (const auto& c : customers_)
        if (c.id == id) return true;
    return false;
}

bool CampusPrintService::isOperator(const std::string& id) const {
    for (const auto& o : operators_)
        if (o.id == id) return true;
    return false;
}

DocumentRecord CampusPrintService::prepareDocument(const Upload& upload, const std::string& ownerId) {
    const Customer& owner = customer(ownerId);
    if (upload.fileName.empty()) throw std::invalid_argument("File name is required");
    const DocumentWorkflow& workflow = workflows_.select(upload.fileName);
    const PreparedDocument prepared = workflow.prepare(upload);
    if (prepared.pages > kMaxPages) {
        throw std::invalid_argument("Document has " + std::to_string(prepared.pages) + " pages; the limit is " +
                                    std::to_string(kMaxPages));
    }
    DocumentRecord record;
    record.ownerId = owner.id;
    record.name = upload.fileName;
    record.format = prepared.format;
    record.workflow = workflow.name();
    record.product = prepared.product;
    record.pages = prepared.pages;
    record.preview = prepared.preview;
    record.uploadedAt = clockutil::timestamp();
    return repository_.addDocument(std::move(record));
}

QuoteRecord CampusPrintService::createQuote(int documentId, const std::string& customerId,
                                            const QuoteOptions& options) {
    const DocumentRecord& document = repository_.document(documentId);
    const Customer& owner = customer(customerId);
    if (document.ownerId != owner.id)
        throw ForbiddenError("Document #" + std::to_string(documentId) + " belongs to another customer");
    if (options.copies < 1 || options.copies > kMaxCopies)
        throw std::invalid_argument("Copies must be between 1 and " + std::to_string(kMaxCopies));

    // Decorator: BasicPrint wrapped once per validated extra.
    const std::vector<std::string> extras = extras_.validate(options.extras);
    const std::unique_ptr<PrintService> service = extras_.build(document.pages, options.copies, extras);

    // Strategy: the category's configured policy prices the subtotal.
    QuoteCalculator calculator(pricing_.selectPricing(owner.category));
    const Money subtotal = service->cost();
    const Money total = calculator.total(subtotal);

    std::string chain = "BasicPrint";
    for (const auto& key : extras) chain += " -> " + extras_.option(key).className;

    QuoteRecord quote;
    quote.documentId = document.id;
    quote.documentName = document.name;
    quote.customerId = owner.id;
    quote.category = toString(owner.category);
    quote.pages = document.pages;
    quote.copies = options.copies;
    quote.extras = extras;
    quote.description = service->description();
    quote.lineItems = service->lineItems();
    quote.subtotal = subtotal;
    quote.total = total;
    quote.discount = subtotal - total;
    quote.pricingKey = pricing_.assignedKey(owner.category);
    quote.pricingName = calculator.pricingName();
    quote.trace = {
        "Factory Method: " + document.workflow + "::createDocument() made a " + document.product + " (" +
            std::to_string(document.pages) + " pages)",
        "Decorator: " + chain + " = subtotal " + withSeparators(subtotal),
        "Strategy: " + quote.category + " category uses " + quote.pricingName + " = total " + withSeparators(total),
    };
    quote.createdAt = clockutil::timestamp();
    return repository_.addQuote(std::move(quote));
}

JobView CampusPrintService::submitJob(int quoteId, const std::string& customerId) {
    QuoteRecord& quote = repository_.quote(quoteId);
    if (quote.customerId != customerId)
        throw ForbiddenError("Quote #" + std::to_string(quoteId) + " belongs to another customer");
    if (quote.jobId) {
        throw std::logic_error("Quote #" + std::to_string(quoteId) + " was already submitted as job #" +
                               std::to_string(*quote.jobId));
    }
    auto job = std::make_shared<PrintJob>(repository_.reserveJobId());
    for (const auto& [info, observer] : subscribers_) job->subscribe(observer);
    quote.jobId = job->id();
    repository_.saveJob({job, quote, clockutil::timestamp()});
    queue_.enqueue(job->id());
    return view(repository_.job(job->id()));
}

JobView CampusPrintService::job(int jobId) const {
    return view(repository_.job(jobId));
}

std::vector<JobView> CampusPrintService::listJobs(const std::string& customerId) const {
    customer(customerId);  // validates the identifier
    std::vector<JobView> result;
    for (const JobRecord* record : repository_.jobs())
        if (record->quote.customerId == customerId) result.push_back(view(*record));
    return result;
}

std::vector<JobView> CampusPrintService::listAllJobs() const {
    std::vector<JobView> result;
    for (const JobRecord* record : repository_.jobs()) result.push_back(view(*record));
    return result;
}

std::vector<JobView> CampusPrintService::listPendingJobs() const {
    std::vector<JobView> result;
    for (const int id : queue_.pendingIds())
        if (repository_.hasJob(id)) result.push_back(view(repository_.job(id)));
    return result;
}

std::optional<JobView> CampusPrintService::processNextJob() {
    if (printing_) {
        throw std::logic_error("Job #" + std::to_string(*printing_) +
                               " is still printing; finish it before starting the next job");
    }
    while (const auto next = queue_.takeNext()) {
        if (!repository_.hasJob(*next)) continue;  // an ID this service never issued
        const JobRecord& record = repository_.job(*next);
        record.job->changeStatus(JobStatus::Printing);
        printing_ = *next;
        return view(record);
    }
    return std::nullopt;
}

JobView CampusPrintService::finishJob(int jobId, JobStatus outcome) {
    if (outcome != JobStatus::Completed && outcome != JobStatus::Failed)
        throw std::invalid_argument("A finished job must be Completed or Failed");
    const JobRecord& record = repository_.job(jobId);
    record.job->changeStatus(outcome);
    if (printing_ == jobId) printing_.reset();
    return view(record);
}

const std::shared_ptr<JobObserver>& CampusPrintService::subscriber(const std::string& key) const {
    for (const auto& [info, observer] : subscribers_)
        if (info.key == key) return observer;
    throw std::invalid_argument("Unknown subscriber '" + key + "'");
}

const std::shared_ptr<JobObserver>& CampusPrintService::authorisedSubscriber(const JobRecord& record,
                                                                             const std::string& key,
                                                                             const std::string& actorId) const {
    const std::shared_ptr<JobObserver>& observer = subscriber(key);
    if (key == "customer-view") {
        if (actorId != record.quote.customerId)
            throw ForbiddenError("Only the job's customer can change its notifications");
    } else if (!isOperator(actorId)) {
        throw ForbiddenError("Only the print room operator can change print-room status consumers");
    }
    return observer;
}

void CampusPrintService::subscribeToJob(int jobId, const std::string& subscriberKey, const std::string& actorId) {
    const JobRecord& record = repository_.job(jobId);
    record.job->subscribe(authorisedSubscriber(record, subscriberKey, actorId));
}

void CampusPrintService::unsubscribeFromJob(int jobId, const std::string& subscriberKey, const std::string& actorId) {
    const JobRecord& record = repository_.job(jobId);
    record.job->unsubscribe(authorisedSubscriber(record, subscriberKey, actorId));
}

std::vector<SubscriberInfo> CampusPrintService::subscribers() const {
    std::vector<SubscriberInfo> result;
    for (const auto& [info, observer] : subscribers_) result.push_back(info);
    return result;
}

void CampusPrintService::assignPricing(CustomerCategory category, const std::string& strategyKey) {
    pricing_.assign(category, strategyKey);
}

JobView CampusPrintService::view(const JobRecord& record) const {
    JobView v;
    v.id = record.job->id();
    v.customerId = record.quote.customerId;
    v.customerName = customer(record.quote.customerId).name;
    v.documentName = record.quote.documentName;
    v.description = record.quote.description;
    v.pages = record.quote.pages;
    v.copies = record.quote.copies;
    v.subtotal = record.quote.subtotal;
    v.total = record.quote.total;
    v.pricingName = record.quote.pricingName;
    v.status = record.job->status();
    v.submittedAt = record.submittedAt;
    for (const auto& [info, observer] : subscribers_)
        if (record.job->isSubscribed(observer)) v.subscribers.push_back(info.key);
    return v;
}

}  // namespace campusprint
