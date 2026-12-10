// In-memory persistence layer. Holds complete records; the queue holds only job IDs.
// Data disappears on restart (persistence is optional in the proposal).
#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "refactored/jobs.h"
#include "refactored/money.h"
#include "refactored/services.h"

namespace campusprint {

struct DocumentRecord {
    int id = 0;
    std::string ownerId;   // the customer who uploaded it
    std::string name;
    std::string format;    // validated format
    std::string workflow;  // concrete creator used
    std::string product;   // concrete product created
    int pages = 0;
    std::string preview;
    std::string uploadedAt;
};

struct QuoteRecord {
    int id = 0;
    int documentId = 0;
    std::string documentName;
    std::string customerId;
    std::string category;
    int pages = 0;
    int copies = 0;
    std::vector<std::string> extras;
    std::string description;
    std::vector<LineItem> lineItems;
    Money subtotal = 0;
    Money discount = 0;
    Money total = 0;
    std::string pricingKey;
    std::string pricingName;
    std::vector<std::string> trace;  // which pattern classes produced this quote
    std::string createdAt;
    std::optional<int> jobId;        // set once submitted
};

struct JobRecord {
    std::shared_ptr<PrintJob> job;
    QuoteRecord quote;  // immutable snapshot taken at submission
    std::string submittedAt;
};

class InMemoryRepository {
public:
    DocumentRecord& addDocument(DocumentRecord record);
    const DocumentRecord& document(int id) const;  // throws NotFoundError

    QuoteRecord& addQuote(QuoteRecord record);
    QuoteRecord& quote(int id);  // throws NotFoundError

    int reserveJobId() { return nextJobId_++; }
    void saveJob(JobRecord record);
    bool hasJob(int id) const { return jobs_.count(id) != 0; }
    const JobRecord& job(int id) const;  // throws NotFoundError
    std::vector<const JobRecord*> jobs() const;

private:
    std::map<int, DocumentRecord> documents_;
    std::map<int, QuoteRecord> quotes_;
    std::map<int, JobRecord> jobs_;
    int nextDocumentId_ = 1;
    int nextQuoteId_ = 1;
    int nextJobId_ = 1;
};

}  // namespace campusprint
