// The nine planned acceptance checks from page 14 of the proposal, run end to end.
#include <algorithm>
#include <memory>
#include <set>
#include <thread>

#include "api/samples.h"
#include "refactored/campus_print_service.h"
#include "test_framework.h"
#include "test_support.h"

using namespace campusprint;

namespace {

struct Fixture {
    LocalQueue queue;
    EventFeed feed;
    CampusPrintService service{queue, feed};

    int tenPageDocument(const std::string& owner) {
        return service.prepareDocument({"ten-pages.txt", samples::text(500)}, owner).id;
    }
};

}  // namespace

TEST(acceptance_1_ten_pages_binding_student_subtotal_1000_total_900) {
    Fixture f;
    const QuoteRecord quote = f.service.createQuote(f.tenPageDocument("S-1001"), "S-1001", {1, {"binding"}});
    CHECK_EQ(quote.pages, 10);
    CHECK_EQ(quote.subtotal, 1000LL);
    CHECK_EQ(quote.total, 900LL);
    CHECK_EQ(quote.discount, 100LL);
}

TEST(acceptance_2_same_request_standard_total_1000) {
    Fixture f;
    const QuoteRecord quote = f.service.createQuote(f.tenPageDocument("V-3001"), "V-3001", {1, {"binding"}});
    CHECK_EQ(quote.subtotal, 1000LL);
    CHECK_EQ(quote.total, 1000LL);
}

TEST(acceptance_3_add_lamination_student_subtotal_3000_total_2700) {
    Fixture f;
    const QuoteRecord quote = f.service.createQuote(f.tenPageDocument("S-1001"), "S-1001", {1, {"lamination", "binding"}});
    CHECK_EQ(quote.subtotal, 3000LL);
    CHECK_EQ(quote.total, 2700LL);
}

TEST(acceptance_4_pdf_becomes_pdf_product_and_unsupported_format_is_rejected) {
    Fixture f;
    const DocumentRecord pdf = f.service.prepareDocument({"lecture.pdf", samples::pdf(3, "Lecture")}, "S-1001");
    CHECK_EQ(pdf.format, std::string("PDF"));
    CHECK_EQ(pdf.product, std::string("PdfDocument"));
    CHECK_EQ(pdf.pages, 3);
    CHECK_THROWS(std::invalid_argument, f.service.prepareDocument({"slides.pptx", "PK\x03\x04"}, "S-1001"));
}

TEST(acceptance_5_valid_transition_each_registered_observer_receives_one_event) {
    PrintJob job(1);
    auto log = std::make_shared<RecordingObserver>();
    auto customer = std::make_shared<RecordingObserver>();
    auto operatorView = std::make_shared<RecordingObserver>();
    job.subscribe(log);
    job.subscribe(customer);
    job.subscribe(operatorView);
    job.changeStatus(JobStatus::Printing);
    for (const auto& observer : {log, customer, operatorView}) {
        CHECK_EQ(observer->events.size(), std::size_t(1));
        CHECK_EQ(observer->events[0].status, JobStatus::Printing);
    }
}

TEST(acceptance_6_unsubscribe_stops_events_and_invalid_transition_is_rejected) {
    PrintJob job(2);
    auto observer = std::make_shared<RecordingObserver>();
    job.subscribe(observer);
    job.unsubscribe(observer);
    job.changeStatus(JobStatus::Printing);
    CHECK_EQ(observer->events.size(), std::size_t(0));
    CHECK_THROWS(std::logic_error, job.changeStatus(JobStatus::Queued));
}

TEST(acceptance_7_two_queue_references_are_the_same_object) {
    auto& customerQueue = PrintQueue::instance();
    auto& operatorQueue = PrintQueue::instance();
    CHECK(&customerQueue == &operatorQueue);
}

TEST(acceptance_8_concurrent_submissions_lose_no_queue_entries) {
    drainSharedQueue();
    constexpr int kThreads = 8;
    constexpr int kPerThread = 250;
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([t] {
            for (int i = 0; i < kPerThread; ++i) PrintQueue::instance().enqueue(t * kPerThread + i);
        });
    }
    for (auto& thread : threads) thread.join();
    CHECK_EQ(PrintQueue::instance().pendingCount(), std::size_t(kThreads * kPerThread));
    drainSharedQueue();
}

TEST(acceptance_9_repeated_dequeue_removes_each_entry_once) {
    drainSharedQueue();
    for (int id = 1; id <= 500; ++id) PrintQueue::instance().enqueue(id);
    std::vector<std::thread> workers;
    std::vector<std::vector<int>> taken(4);
    for (int w = 0; w < 4; ++w) {
        workers.emplace_back([w, &taken] {
            while (auto id = PrintQueue::instance().takeNext()) taken[static_cast<std::size_t>(w)].push_back(*id);
        });
    }
    for (auto& worker : workers) worker.join();
    std::multiset<int> all;
    for (const auto& list : taken) all.insert(list.begin(), list.end());
    CHECK_EQ(all.size(), std::size_t(500));
    CHECK_EQ(std::set<int>(all.begin(), all.end()).size(), std::size_t(500));
    CHECK(!PrintQueue::instance().takeNext().has_value());
}
