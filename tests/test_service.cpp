// Application-service tests: the orchestration on page 13, ownership rules and the plan's
// review-focus inputs.
#include "api/samples.h"
#include "refactored/campus_print_service.h"
#include "refactored/errors.h"
#include "test_framework.h"
#include "test_support.h"

using namespace campusprint;

namespace {

struct Fixture {
    LocalQueue queue;
    EventFeed feed;
    CampusPrintService service{queue, feed};

    int document(const std::string& owner = "S-1001", int pages = 10) {
        return service.prepareDocument({"doc.pdf", samples::pdf(pages, "Doc")}, owner).id;
    }
    int quote(const std::string& customer = "S-1001", std::vector<std::string> extras = {"binding"}, int copies = 1) {
        return service.createQuote(document(customer), customer, {copies, std::move(extras)}).id;
    }
    JobView submit(const std::string& customer = "S-1001", std::vector<std::string> extras = {"binding"}) {
        return service.submitJob(quote(customer, std::move(extras)), customer);
    }
};

}  // namespace

TEST(service_rejects_out_of_range_copies) {
    Fixture f;
    const int doc = f.document();
    CHECK_THROWS(std::invalid_argument, f.service.createQuote(doc, "S-1001", {0, {}}));
    CHECK_THROWS(std::invalid_argument, f.service.createQuote(doc, "S-1001", {-3, {}}));
    CHECK_THROWS(std::invalid_argument, f.service.createQuote(doc, "S-1001", {kMaxCopies + 1, {}}));
    CHECK_EQ(f.service.createQuote(doc, "S-1001", {kMaxCopies, {}}).copies, kMaxCopies);
}

TEST(service_rejects_documents_over_the_page_limit) {
    Fixture f;
    CHECK_THROWS(std::invalid_argument,
                 f.service.prepareDocument({"huge.pdf", samples::pdf(kMaxPages + 1, "Huge")}, "S-1001"));
}

TEST(service_rejects_bad_extras) {
    Fixture f;
    const int doc = f.document();
    CHECK_THROWS(std::invalid_argument, f.service.createQuote(doc, "S-1001", {1, {"binding", "binding"}}));
    CHECK_THROWS(std::invalid_argument, f.service.createQuote(doc, "S-1001", {1, {"glitter"}}));
    CHECK_THROWS(std::invalid_argument, f.service.createQuote(doc, "S-1001", {1, {"stapling", "binding"}}));
}

TEST(service_rejects_unknown_identifiers) {
    Fixture f;
    CHECK_THROWS(NotFoundError, f.service.createQuote(999, "S-1001", {1, {}}));
    CHECK_THROWS(NotFoundError, f.service.createQuote(f.document(), "X-0000", {1, {}}));
    CHECK_THROWS(NotFoundError, f.service.prepareDocument({"a.txt", "hello"}, "X-0000"));
    CHECK_THROWS(NotFoundError, f.service.submitJob(999, "S-1001"));
    CHECK_THROWS(NotFoundError, f.service.finishJob(999, JobStatus::Completed));
    CHECK_THROWS(NotFoundError, f.service.subscribeToJob(999, "dashboard", "OP-01"));
    CHECK_THROWS(NotFoundError, f.service.job(999));
}

TEST(service_rejects_double_submission_of_a_quote) {
    Fixture f;
    const int quoteId = f.quote();
    f.service.submitJob(quoteId, "S-1001");
    CHECK_THROWS(std::logic_error, f.service.submitJob(quoteId, "S-1001"));
    CHECK_EQ(f.queue.pendingCount(), std::size_t(1));
}

TEST(service_customers_cannot_use_another_customers_document_or_quote) {
    Fixture f;
    const int doc = f.document("S-1001");
    CHECK_THROWS(ForbiddenError, f.service.createQuote(doc, "S-1002", {1, {}}));
    const int quoteId = f.quote("S-1001");
    CHECK_THROWS(ForbiddenError, f.service.submitJob(quoteId, "S-1002"));
    CHECK_EQ(f.queue.pendingCount(), std::size_t(0));
}

TEST(service_only_customers_own_documents) {
    Fixture f;
    CHECK(f.service.isOperator("OP-01"));
    CHECK(!f.service.isOperator("S-1001"));
    CHECK_THROWS(NotFoundError, f.service.prepareDocument({"a.txt", "hello"}, "OP-01"));
}

TEST(service_subscription_changes_follow_roles) {
    Fixture f;
    const JobView job = f.submit("S-1001");
    f.service.unsubscribeFromJob(job.id, "customer-view", "S-1001");      // owner: own notifications
    CHECK_THROWS(ForbiddenError, f.service.subscribeToJob(job.id, "customer-view", "S-1002"));
    CHECK_THROWS(ForbiddenError, f.service.subscribeToJob(job.id, "customer-view", "OP-01"));
    CHECK_THROWS(ForbiddenError, f.service.unsubscribeFromJob(job.id, "dashboard", "S-1001"));
    f.service.unsubscribeFromJob(job.id, "dashboard", "OP-01");          // operator: print-room consumers
    CHECK_EQ(f.service.job(job.id).subscribers.size(), std::size_t(2));
    CHECK_THROWS(std::invalid_argument, f.service.subscribeToJob(job.id, "pager", "OP-01"));
}

TEST(service_quote_snapshot_survives_a_pricing_swap) {
    Fixture f;
    const JobView job = f.submit("T-2001", {"binding"});  // staff: 1000 -> 850
    f.service.assignPricing(CustomerCategory::Staff, "promotion");
    CHECK_EQ(f.service.listJobs("T-2001").at(0).total, 850LL);
    CHECK_EQ(job.total, 850LL);
    const QuoteRecord later = f.service.createQuote(f.document("T-2001"), "T-2001", {1, {"binding"}});
    CHECK_EQ(later.total, 800LL);
    CHECK_EQ(later.pricingKey, std::string("promotion"));
}

TEST(service_quote_carries_itemised_charges_and_pattern_trace) {
    Fixture f;
    const QuoteRecord quote = f.service.createQuote(f.document(), "S-1001", {2, {"lamination"}});
    CHECK_EQ(quote.lineItems.size(), std::size_t(2));
    CHECK_EQ(quote.subtotal, 50LL * 10 * 2 + 200LL * 10 * 2);
    CHECK_EQ(quote.description, std::string("Basic printing + lamination"));
    CHECK_EQ(quote.trace.size(), std::size_t(3));
    CHECK(quote.trace[0].find("PdfWorkflow") != std::string::npos);
    CHECK(quote.trace[1].find("Lamination") != std::string::npos);
    CHECK(quote.trace[2].find("Student pricing") != std::string::npos);
}

TEST(service_end_to_end_submit_process_finish) {
    Fixture f;
    const JobView first = f.submit("S-1001");
    const JobView second = f.submit("V-3001", {});
    CHECK_EQ(first.status, JobStatus::Queued);
    CHECK_EQ(f.service.listPendingJobs().size(), std::size_t(2));

    const auto started = f.service.processNextJob();
    CHECK(started.has_value());
    CHECK_EQ(started->id, first.id);
    CHECK_EQ(started->status, JobStatus::Printing);
    CHECK_THROWS(std::logic_error, f.service.processNextJob());  // one worker prints sequentially

    CHECK_EQ(f.service.finishJob(first.id, JobStatus::Completed).status, JobStatus::Completed);
    CHECK_EQ(f.service.processNextJob()->id, second.id);
    CHECK_EQ(f.service.finishJob(second.id, JobStatus::Failed).status, JobStatus::Failed);
    CHECK(!f.service.processNextJob().has_value());

    CHECK_EQ(f.service.activity().size(), std::size_t(4));
    CHECK_EQ(f.service.dashboard().completed, 1);
    CHECK_EQ(f.service.dashboard().failed, 1);
    CHECK_EQ(f.service.listJobs("S-1001").size(), std::size_t(1));
    CHECK_EQ(f.service.listAllJobs().size(), std::size_t(2));
}

TEST(service_finish_requires_a_printing_job_and_a_final_outcome) {
    Fixture f;
    const JobView job = f.submit();
    CHECK_THROWS(std::logic_error, f.service.finishJob(job.id, JobStatus::Completed));  // still queued
    f.service.processNextJob();
    CHECK_THROWS(std::invalid_argument, f.service.finishJob(job.id, JobStatus::Queued));
}

TEST(service_unsubscribed_customer_view_gets_no_events) {
    Fixture f;
    const JobView job = f.submit();
    CHECK_EQ(job.subscribers.size(), std::size_t(4));
    f.service.unsubscribeFromJob(job.id, "customer-view", "S-1001");
    f.service.processNextJob();
    for (const auto& event : f.feed.since(0)) CHECK(event.channel != "customer:S-1001");
    CHECK_EQ(f.feed.since(0).size(), std::size_t(1));  // operator view only
    f.service.subscribeToJob(job.id, "customer-view", "S-1001");
    f.service.finishJob(job.id, JobStatus::Completed);
    CHECK_EQ(f.feed.since(0).back().channel, std::string("customer:S-1001"));
}
