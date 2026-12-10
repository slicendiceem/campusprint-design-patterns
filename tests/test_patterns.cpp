// Unit tests for the five pattern implementations in the refactored design.
#include <memory>

#include "api/samples.h"
#include "refactored/documents.h"
#include "refactored/extras.h"
#include "refactored/jobs.h"
#include "refactored/observers.h"
#include "refactored/pricing.h"
#include "refactored/pricing_registry.h"
#include "refactored/queue.h"
#include "refactored/services.h"
#include "test_framework.h"
#include "test_support.h"

using namespace campusprint;

// ---------- Strategy ----------

TEST(strategy_concrete_policies_follow_business_rules) {
    CHECK_EQ(StandardPricing().apply(1000), 1000LL);
    CHECK_EQ(StudentPricing().apply(1000), 900LL);
    CHECK_EQ(StaffPricing().apply(1000), 850LL);
    CHECK_EQ(PromotionPricing().apply(1000), 800LL);
}

TEST(strategy_rounds_to_nearest_minor_unit) {
    CHECK_EQ(StudentPricing().apply(55), 50LL);   // 49.5 -> 50
    CHECK_EQ(StaffPricing().apply(55), 47LL);     // 46.75 -> 47
    CHECK_EQ(StaffPricing().apply(50), 43LL);     // 42.5 -> 43
    CHECK_EQ(StudentPricing().apply(0), 0LL);
}

TEST(strategy_rejects_negative_and_overflowing_subtotals) {
    CHECK_THROWS(std::invalid_argument, StudentPricing().apply(-1));
    CHECK_THROWS(std::invalid_argument, StaffPricing().apply(kMaxSubtotal + 1));
}

TEST(strategy_calculator_swaps_pricing_at_runtime) {
    QuoteCalculator calculator(std::make_unique<StudentPricing>());
    CHECK_EQ(calculator.total(1000), 900LL);
    calculator.setPricing(std::make_unique<StandardPricing>());
    CHECK_EQ(calculator.total(1000), 1000LL);
    CHECK_THROWS(std::invalid_argument, calculator.setPricing(nullptr));
}

TEST(strategy_registry_maps_categories_and_can_be_reassigned) {
    PricingRegistry registry;
    CHECK_EQ(registry.selectPricing(CustomerCategory::Student)->apply(1000), 900LL);
    CHECK_EQ(registry.selectPricing(CustomerCategory::Staff)->apply(1000), 850LL);
    CHECK_EQ(registry.selectPricing(CustomerCategory::Standard)->apply(1000), 1000LL);
    registry.assign(CustomerCategory::Staff, "promotion");
    CHECK_EQ(registry.selectPricing(CustomerCategory::Staff)->apply(1000), 800LL);
    CHECK_EQ(registry.assignedKey(CustomerCategory::Staff), std::string("promotion"));
    CHECK_THROWS(std::invalid_argument, registry.assign(CustomerCategory::Student, "free-for-all"));
}

TEST(strategy_category_names_parse_case_insensitively) {
    CHECK(parseCategory("student") == CustomerCategory::Student);
    CHECK(parseCategory("Staff") == CustomerCategory::Staff);
    CHECK_THROWS(std::invalid_argument, parseCategory("vip"));
}

// ---------- Decorator ----------

TEST(decorator_spec_example_costs_3000) {
    std::unique_ptr<PrintService> service = std::make_unique<BasicPrint>(10, 1);
    service = std::make_unique<Lamination>(std::move(service), 10, 1);
    service = std::make_unique<Binding>(std::move(service), 1);
    CHECK_EQ(service->cost(), 3000LL);
    CHECK_EQ(service->description(), std::string("Basic printing + lamination + binding"));
    const auto items = service->lineItems();
    CHECK_EQ(items.size(), std::size_t(3));
    CHECK_EQ(items[0].amount, 500LL);
    CHECK_EQ(items[1].amount, 2000LL);
    CHECK_EQ(items[2].amount, 500LL);
}

TEST(decorator_new_stapling_extra_wraps_any_service) {
    std::unique_ptr<PrintService> service = std::make_unique<BasicPrint>(4, 3);
    service = std::make_unique<Stapling>(std::move(service), 3);
    CHECK_EQ(service->cost(), 50LL * 4 * 3 + 25LL * 3);
    CHECK_EQ(service->description(), std::string("Basic printing + stapling"));
}

TEST(decorator_rejects_invalid_quantities_and_missing_service) {
    CHECK_THROWS(std::invalid_argument, BasicPrint(0, 1));
    CHECK_THROWS(std::invalid_argument, BasicPrint(3, -2));
    CHECK_THROWS(std::invalid_argument, Binding(nullptr, 1));
}

TEST(decorator_catalog_builds_in_catalog_order) {
    ExtrasCatalog catalog;
    const auto service = catalog.build(10, 1, {"binding", "lamination"});
    CHECK_EQ(service->cost(), 3000LL);
    CHECK_EQ(service->description(), std::string("Basic printing + lamination + binding"));
}

TEST(decorator_catalog_rejects_duplicate_unknown_and_incompatible_extras) {
    ExtrasCatalog catalog;
    CHECK_THROWS(std::invalid_argument, catalog.validate({"binding", "binding"}));
    CHECK_THROWS(std::invalid_argument, catalog.validate({"gold-leaf"}));
    CHECK_THROWS(std::invalid_argument, catalog.validate({"binding", "stapling"}));
    CHECK_EQ(catalog.validate({}).size(), std::size_t(0));
}

// ---------- Factory Method ----------

TEST(factory_pdf_workflow_counts_page_objects_not_page_tree) {
    PdfWorkflow workflow;
    const PreparedDocument prepared = workflow.prepare({"thesis.pdf", samples::pdf(7, "Thesis")});
    CHECK_EQ(prepared.pages, 7);
    CHECK_EQ(prepared.product, std::string("PdfDocument"));
    CHECK(prepared.preview.find("7 pages") != std::string::npos);
}

TEST(factory_pdf_rejects_files_without_pdf_header_or_pages) {
    PdfWorkflow workflow;
    CHECK_THROWS(std::invalid_argument, workflow.prepare({"fake.pdf", "hello"}));
    CHECK_THROWS(std::invalid_argument, workflow.prepare({"empty.pdf", "%PDF-1.4\n%%EOF"}));
}

TEST(factory_text_pages_are_50_wrapped_lines) {
    TextWorkflow workflow;
    CHECK_EQ(workflow.prepare({"a.txt", samples::text(50)}).pages, 1);
    CHECK_EQ(workflow.prepare({"b.txt", samples::text(51)}).pages, 2);
    CHECK_EQ(workflow.prepare({"c.txt", samples::text(500)}).pages, 10);
    // One 160-character line wraps to two printed lines.
    CHECK_EQ(workflow.prepare({"d.txt", std::string(160, 'x') + "\n" + samples::text(49)}).pages, 2);
}

TEST(factory_text_rejects_empty_binary_and_invalid_utf8) {
    TextWorkflow workflow;
    CHECK_THROWS(std::invalid_argument, workflow.prepare({"e.txt", ""}));
    CHECK_THROWS(std::invalid_argument, workflow.prepare({"f.txt", std::string("abc\0def", 7)}));
    CHECK_THROWS(std::invalid_argument, workflow.prepare({"g.txt", "caf\xE9"}));
}

TEST(factory_image_workflow_reads_png_dimensions) {
    ImageWorkflow workflow;
    const PreparedDocument prepared = workflow.prepare({"poster.png", samples::png(640, 480)});
    CHECK_EQ(prepared.pages, 1);
    CHECK(prepared.preview.find("640 x 480") != std::string::npos);
    CHECK_THROWS(std::invalid_argument, workflow.prepare({"bad.png", "not an image"}));
}

TEST(factory_registry_routes_by_extension_and_rejects_unknown) {
    WorkflowRegistry registry = WorkflowRegistry::withDefaultWorkflows();
    CHECK_EQ(registry.select("Report.PDF").name(), std::string("PdfWorkflow"));
    CHECK_EQ(registry.select("notes.txt").name(), std::string("TextWorkflow"));
    CHECK_EQ(registry.select("photo.jpeg").name(), std::string("ImageWorkflow"));
    CHECK_THROWS(std::invalid_argument, registry.select("slides.pptx"));
    CHECK_THROWS(std::invalid_argument, registry.select("no-extension"));
}

// ---------- Observer ----------

TEST(observer_valid_transition_notifies_each_subscriber_once) {
    PrintJob job(1);
    auto a = std::make_shared<RecordingObserver>();
    auto b = std::make_shared<RecordingObserver>();
    job.subscribe(a);
    job.subscribe(b);
    job.subscribe(a);  // duplicate subscription is ignored
    job.changeStatus(JobStatus::Printing);
    CHECK_EQ(a->events.size(), std::size_t(1));
    CHECK_EQ(b->events.size(), std::size_t(1));
    CHECK_EQ(a->events[0].jobId, 1);
    CHECK_EQ(a->events[0].previous, JobStatus::Queued);
    CHECK_EQ(a->events[0].status, JobStatus::Printing);
}

TEST(observer_unsubscribed_observer_gets_no_later_events) {
    PrintJob job(2);
    auto a = std::make_shared<RecordingObserver>();
    job.subscribe(a);
    job.changeStatus(JobStatus::Printing);
    job.unsubscribe(a);
    job.changeStatus(JobStatus::Completed);
    CHECK_EQ(a->events.size(), std::size_t(1));
    CHECK(!job.isSubscribed(a));
}

TEST(observer_invalid_transitions_are_rejected_without_events) {
    PrintJob job(3);
    auto a = std::make_shared<RecordingObserver>();
    job.subscribe(a);
    CHECK_THROWS(std::logic_error, job.changeStatus(JobStatus::Completed));
    CHECK_THROWS(std::logic_error, job.changeStatus(JobStatus::Queued));
    job.changeStatus(JobStatus::Printing);
    job.changeStatus(JobStatus::Failed);
    CHECK_THROWS(std::logic_error, job.changeStatus(JobStatus::Printing));
    CHECK_EQ(a->events.size(), std::size_t(2));
    CHECK_EQ(job.status(), JobStatus::Failed);
}

TEST(observer_expired_subscriber_is_skipped_and_not_kept_alive) {
    PrintJob job(4);
    auto kept = std::make_shared<RecordingObserver>();
    std::weak_ptr<RecordingObserver> closed;
    {
        auto temporary = std::make_shared<RecordingObserver>();
        closed = temporary;
        job.subscribe(temporary);
        job.subscribe(kept);
    }
    CHECK(closed.expired());
    job.changeStatus(JobStatus::Printing);
    CHECK_EQ(kept->events.size(), std::size_t(1));
    CHECK_EQ(job.observerCount(), std::size_t(1));
}

TEST(observer_rejects_null_subscriber) {
    PrintJob job(5);
    CHECK_THROWS(std::invalid_argument, job.subscribe(nullptr));
}

TEST(observer_activity_log_dashboard_and_feed_record_events) {
    EventFeed feed;
    auto log = std::make_shared<ActivityLog>();
    auto dashboard = std::make_shared<DashboardObserver>();
    auto operatorView = std::make_shared<OperatorViewPublisher>(feed);
    auto customerView = std::make_shared<CustomerViewPublisher>(feed, [](int) { return std::string("S-1001"); });
    PrintJob job(9);
    job.subscribe(log);
    job.subscribe(dashboard);
    job.subscribe(operatorView);
    job.subscribe(customerView);
    job.changeStatus(JobStatus::Printing);
    job.changeStatus(JobStatus::Completed);

    CHECK_EQ(log->entries().size(), std::size_t(2));
    CHECK_EQ(log->entries()[1].status, JobStatus::Completed);
    CHECK_EQ(dashboard->snapshot().started, 1);
    CHECK_EQ(dashboard->snapshot().completed, 1);
    CHECK_EQ(dashboard->snapshot().printingNow, 0);
    const auto events = feed.since(0);
    CHECK_EQ(events.size(), std::size_t(4));
    CHECK_EQ(events[0].channel, std::string("operator"));
    CHECK_EQ(events[1].channel, std::string("customer:S-1001"));
    CHECK_EQ(feed.since(events[1].sequence).size(), std::size_t(2));
}

// ---------- Singleton ----------

TEST(singleton_two_references_are_the_same_object) {
    auto& customerQueue = PrintQueue::instance();
    auto& operatorQueue = PrintQueue::instance();
    CHECK(&customerQueue == &operatorQueue);
}

TEST(singleton_job_enqueued_by_one_module_is_seen_by_another) {
    drainSharedQueue();
    PrintQueue::instance().enqueue(101);
    JobQueue& operatorView = PrintQueue::instance();
    CHECK_EQ(operatorView.pendingCount(), std::size_t(1));
    CHECK(operatorView.takeNext() == std::optional<int>(101));
}
