// The legacy baseline must work (same business results as the refactored version) while still
// showing each change-related design problem.
#include "api/samples.h"
#include "legacy/legacy_documents.h"
#include "legacy/legacy_jobs.h"
#include "legacy/legacy_pricing.h"
#include "legacy/legacy_print_shop.h"
#include "legacy/legacy_queue.h"
#include "legacy/legacy_services.h"
#include "refactored/campus_print_service.h"
#include "test_framework.h"
#include "test_support.h"

TEST(legacy_and_refactored_quotes_are_equivalent) {
    LocalQueue queue;
    campusprint::EventFeed feed;
    campusprint::CampusPrintService service(queue, feed);
    legacy::LegacyPrintShop shop;

    const legacy::Customer standard("Guest");
    const legacy::StudentCustomer student("Mariam");
    const legacy::StaffCustomer staff("Hany");
    const std::vector<std::pair<const legacy::Customer*, std::string>> customers{
        {&standard, "V-3001"}, {&student, "S-1001"}, {&staff, "T-2001"}};

    for (const int lines : {1, 50, 51, 500, 1234}) {
        const std::string bytes = samples::text(lines);
        for (const auto& [legacyCustomer, customerId] : customers) {
            const int documentId = service.prepareDocument({"doc.txt", bytes}, customerId).id;
            for (const int copies : {1, 3, 17}) {
                for (const bool laminate : {false, true}) {
                    for (const bool bind : {false, true}) {
                        std::vector<std::string> extras;
                        if (laminate) extras.push_back("lamination");
                        if (bind) extras.push_back("binding");
                        const auto modern = service.createQuote(documentId, customerId, {copies, extras});
                        const auto old = shop.quote({"doc.txt", legacy::Format::Text, bytes}, copies, laminate, bind,
                                                    *legacyCustomer);
                        CHECK_EQ(old.pages, modern.pages);
                        CHECK_EQ(static_cast<long long>(old.subtotal), modern.subtotal);
                        CHECK_EQ(static_cast<long long>(old.total), modern.total);
                        CHECK_EQ(old.description, modern.description);
                    }
                }
            }
        }
    }
}

TEST(legacy_customer_subclasses_hold_pricing) {
    CHECK_EQ(legacy::StudentCustomer("a").price(1000), 900);
    CHECK_EQ(legacy::StaffCustomer("b").price(1000), 850);
    CHECK_EQ(legacy::PromotionalStaffCustomer("c").price(1000), 800);
}

TEST(legacy_combination_classes_cost_the_same_as_decorators) {
    CHECK_EQ(legacy::LaminatedBoundPrint(10, 1).cost(), 3000);
    CHECK_EQ(legacy::FlagPrintOrder(10, 1, true, true).cost(), 3000);
    CHECK_EQ(legacy::makePrint(10, 1, false, true)->description(), std::string("Basic printing + binding"));
}

TEST(legacy_prepare_upload_rejects_formats_it_was_not_edited_for) {
    CHECK_EQ(legacy::prepareUpload({"a.pdf", legacy::Format::Pdf, samples::pdf(4, "A")}).pages, 4);
    CHECK_THROWS(std::invalid_argument, legacy::prepareUpload({"p.png", legacy::Format::Image, samples::png(10, 10)}));
}

TEST(legacy_print_job_updates_every_hard_wired_screen) {
    legacy::CustomerScreen customer;
    legacy::OperatorScreen operatorScreen;
    legacy::ActivityLog log;
    legacy::PrintJob job(7, customer, operatorScreen, log);
    job.changeStatus(legacy::JobStatus::Printing);
    CHECK_EQ(customer.lines.size(), std::size_t(1));
    CHECK_EQ(operatorScreen.lines.size(), std::size_t(1));
    CHECK_EQ(log.lines.size(), std::size_t(1));
    CHECK_THROWS(std::logic_error, job.changeStatus(legacy::JobStatus::Queued));
}

TEST(legacy_independent_queues_lose_jobs) {
    legacy::PrintQueue customerQueue;
    legacy::PrintQueue operatorQueue;
    customerQueue.enqueue(101);
    CHECK(&customerQueue != &operatorQueue);
    CHECK_EQ(operatorQueue.pendingCount(), std::size_t(0));
}

TEST(legacy_print_shop_runs_end_to_end) {
    legacy::LegacyPrintShop shop;
    const legacy::StudentCustomer student("Mariam");
    const auto quote = shop.quote({"essay.txt", legacy::Format::Text, samples::text(500)}, 1, false, true, student);
    const int jobId = shop.submit(quote, student);
    CHECK_EQ(shop.pendingCount(), std::size_t(1));
    CHECK(shop.processNext() == std::optional<int>(jobId));
    shop.finish(jobId, true);
    CHECK_EQ(shop.statusOf(jobId), legacy::JobStatus::Completed);
    CHECK_EQ(shop.activityLog().lines.size(), std::size_t(2));
}
