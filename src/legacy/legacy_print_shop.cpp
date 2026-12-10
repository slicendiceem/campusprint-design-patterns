#include "legacy/legacy_print_shop.h"

#include <stdexcept>

namespace legacy {

LegacyPrintShop::Quote LegacyPrintShop::quote(const Upload& upload, int copies, bool laminate, bool bind,
                                              const Customer& customer) const {
    if (copies <= 0) throw std::invalid_argument("Invalid quantity");
    const PreparedDocument prepared = prepareUpload(upload);
    const std::unique_ptr<BasicPrint> service = makePrint(prepared.pages, copies, laminate, bind);
    Quote q;
    q.pages = prepared.pages;
    q.copies = copies;
    q.laminate = laminate;
    q.bind = bind;
    q.subtotal = service->cost();
    q.total = customer.price(q.subtotal);
    q.description = service->description();
    return q;
}

int LegacyPrintShop::submit(const Quote&, const Customer&) {
    const int id = nextId_++;
    jobs_[id] = std::make_unique<PrintJob>(id, customerScreen_, operatorScreen_, activityLog_);
    queue_.enqueue(id);
    return id;
}

std::optional<int> LegacyPrintShop::processNext() {
    const auto next = queue_.takeNext();
    if (next) jobs_.at(*next)->changeStatus(JobStatus::Printing);
    return next;
}

void LegacyPrintShop::finish(int jobId, bool success) {
    jobs_.at(jobId)->changeStatus(success ? JobStatus::Completed : JobStatus::Failed);
}

}  // namespace legacy
