#include "refactored/repository.h"

#include "refactored/errors.h"

namespace campusprint {

DocumentRecord& InMemoryRepository::addDocument(DocumentRecord record) {
    record.id = nextDocumentId_++;
    return documents_[record.id] = std::move(record);
}

const DocumentRecord& InMemoryRepository::document(int id) const {
    const auto it = documents_.find(id);
    if (it == documents_.end()) throw NotFoundError("Unknown document #" + std::to_string(id));
    return it->second;
}

QuoteRecord& InMemoryRepository::addQuote(QuoteRecord record) {
    record.id = nextQuoteId_++;
    return quotes_[record.id] = std::move(record);
}

QuoteRecord& InMemoryRepository::quote(int id) {
    const auto it = quotes_.find(id);
    if (it == quotes_.end()) throw NotFoundError("Unknown quote #" + std::to_string(id));
    return it->second;
}

void InMemoryRepository::saveJob(JobRecord record) {
    const int id = record.job->id();
    jobs_.insert_or_assign(id, std::move(record));
}

const JobRecord& InMemoryRepository::job(int id) const {
    const auto it = jobs_.find(id);
    if (it == jobs_.end()) throw NotFoundError("Unknown job #" + std::to_string(id));
    return it->second;
}

std::vector<const JobRecord*> InMemoryRepository::jobs() const {
    std::vector<const JobRecord*> result;
    for (const auto& [id, record] : jobs_) result.push_back(&record);
    return result;
}

}  // namespace campusprint
