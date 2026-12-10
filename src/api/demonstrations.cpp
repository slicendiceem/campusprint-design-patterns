#include "api/demonstrations.h"

#include <sstream>
#include <type_traits>

#include "api/samples.h"
#include "legacy/legacy_documents.h"
#include "legacy/legacy_jobs.h"
#include "legacy/legacy_pricing.h"
#include "legacy/legacy_queue.h"
#include "legacy/legacy_services.h"
#include "refactored/errors.h"

namespace api {

using namespace campusprint;

namespace {

std::string n(long long value) { return std::to_string(value); }

template <typename Action>
std::string rejection(Action action) {
    try {
        action();
    } catch (const std::exception& error) {
        return std::string("rejected: ") + error.what();
    }
    return "accepted (unexpected)";
}

std::string address(const void* pointer) {
    std::ostringstream out;
    out << pointer;
    return out.str();
}

DemoResult strategy(CampusPrintService& service) {
    DemoResult r;
    r.problem = "Pricing lives in Customer subclasses, so changing a discount means changing what the customer is.";

    legacy::StudentCustomer mariam("Mariam");
    r.legacyLog.push_back("StudentCustomer mariam(\"Mariam\");  mariam.price(1000) = " + n(mariam.price(1000)));
    r.legacyLog.push_back("Change request 1: Mariam loses student eligibility.");
    legacy::Customer mariamAgain("Mariam");
    r.legacyLog.push_back("  price() is fixed by the class, so a new object is built: Customer mariam2(\"Mariam\");  price(1000) = " +
                          n(mariamAgain.price(1000)));
    r.legacyLog.push_back("  Anything still holding the old StudentCustomer keeps the discount: mariam.price(1000) = " +
                          n(mariam.price(1000)));
    r.legacyLog.push_back("Change request 2: staff get a temporary 20% promotion.");
    legacy::PromotionalStaffCustomer hany("Hany");
    r.legacyLog.push_back("  New subclass PromotionalStaffCustomer; hany.price(1000) = " + n(hany.price(1000)) +
                          ", and every staff object must be re-created as that type.");
    r.legacyLog.push_back("Customer hierarchy is now: Customer, StudentCustomer, StaffCustomer, PromotionalStaffCustomer.");

    QuoteCalculator calculator(std::make_unique<StudentPricing>());
    r.refactoredLog.push_back("QuoteCalculator calculator(std::make_unique<StudentPricing>());  total(1000) = " +
                              n(calculator.total(1000)));
    calculator.setPricing(std::make_unique<StandardPricing>());
    r.refactoredLog.push_back("Change request 1: calculator.setPricing(std::make_unique<StandardPricing>());  total(1000) = " +
                              n(calculator.total(1000)) + "  (the customer object is untouched)");
    calculator.setPricing(std::make_unique<PromotionPricing>());
    r.refactoredLog.push_back("Change request 2: calculator.setPricing(std::make_unique<PromotionPricing>());  total(1000) = " +
                              n(calculator.total(1000)));
    r.refactoredLog.push_back(rejection([&] { calculator.setPricing(nullptr); }) + "  (setPricing(nullptr))");
    r.refactoredLog.push_back("Live application: the Staff category currently uses '" +
                              service.pricing().assignedKey(CustomerCategory::Staff) +
                              "'. Change it on the Operator screen; quotes made later use the new policy, submitted jobs keep their snapshot.");

    r.legacyChanges = {"New subclass PromotionalStaffCustomer", "Re-create every affected customer object",
                       "Edit every place that constructs customers or checks their type"};
    r.refactoredChanges = {"New class PromotionPricing (one apply() method)", "One registration line in PricingRegistry",
                           "Assign it to a category at runtime; Customer and QuoteCalculator do not change"};
    return r;
}

DemoResult decorator(CampusPrintService& service) {
    DemoResult r;
    r.problem = "One class per combination of extras: n yes/no extras need up to 2^n classes per base service.";

    r.legacyLog.push_back("LaminatedBoundPrint(10 pages, 1 copy).cost() = " + n(legacy::LaminatedBoundPrint(10, 1).cost()));
    r.legacyLog.push_back("FlagPrintOrder(10, 1, laminated, bound).cost() = " +
                          n(legacy::FlagPrintOrder(10, 1, true, true).cost()) + "  (flag version: one growing cost() method)");
    r.legacyLog.push_back("Classes for 2 extras: BasicPrint, LaminatedPrint, BoundPrint, LaminatedBoundPrint = 4");
    r.legacyLog.push_back("Change request: add stapling.");
    r.legacyLog.push_back("  Up to 2^3 = 8 classes: add StapledPrint, LaminatedStapledPrint, BoundStapledPrint, LaminatedBoundStapledPrint");
    r.legacyLog.push_back("  makePrint() gains a fourth parameter and more branches; FlagPrintOrder gains a field and a branch.");
    r.legacyLog.push_back("  Binding and stapling cannot be combined, so two of the new classes must also refuse to exist.");

    std::unique_ptr<PrintService> spec = std::make_unique<BasicPrint>(10, 1);
    spec = std::make_unique<Lamination>(std::move(spec), 10, 1);
    spec = std::make_unique<Binding>(std::move(spec), 1);
    r.refactoredLog.push_back("BasicPrint(10, 1) -> Lamination -> Binding: cost() = " + n(spec->cost()) + ", \"" +
                              spec->description() + "\"");
    std::unique_ptr<PrintService> stapled = std::make_unique<BasicPrint>(10, 1);
    stapled = std::make_unique<Lamination>(std::move(stapled), 10, 1);
    stapled = std::make_unique<Stapling>(std::move(stapled), 1);
    r.refactoredLog.push_back("Change request: new Stapling decorator. BasicPrint(10, 1) -> Lamination -> Stapling: cost() = " +
                              n(stapled->cost()) + ", \"" + stapled->description() + "\"");
    r.refactoredLog.push_back("ExtrasCatalog, binding + stapling: " +
                              rejection([&] { service.extras().validate({"binding", "stapling"}); }));
    r.refactoredLog.push_back("ExtrasCatalog, lamination twice: " +
                              rejection([&] { service.extras().validate({"lamination", "lamination"}); }));
    r.refactoredLog.push_back("Classes for 3 extras: PrintService, BasicPrint, PrintDecorator + one decorator per extra = 6");

    r.legacyChanges = {"4 new combination classes", "Edit makePrint() (new parameter + branches)",
                       "Edit FlagPrintOrder (new field + branch)", "Hand-code the binding/stapling exclusion"};
    r.refactoredChanges = {"New class Stapling (a PrintDecorator)",
                           "One ExtrasCatalog entry with its price note and incompatibility",
                           "BasicPrint, Lamination, Binding and the quote workflow do not change"};
    return r;
}

DemoResult factoryMethod(CampusPrintService& service) {
    DemoResult r;
    r.problem = "prepareUpload() both runs the stable workflow and picks the concrete document class with if/else.";

    r.legacyLog.push_back("prepareUpload(lecture-notes.pdf, Format::Pdf) -> " +
                          n(legacy::prepareUpload({"lecture-notes.pdf", legacy::Format::Pdf, samples::pdf(12, "L")}).pages) +
                          " pages");
    r.legacyLog.push_back("prepareUpload(essay.txt, Format::Text) -> " +
                          n(legacy::prepareUpload({"essay.txt", legacy::Format::Text, samples::text(500)}).pages) +
                          " pages");
    r.legacyLog.push_back("Change request: image support. prepareUpload(poster.png, Format::Image) -> " +
                          rejection([] { legacy::prepareUpload({"poster.png", legacy::Format::Image, samples::png(800, 600)}); }));
    r.legacyLog.push_back("  Fixing it means editing the if/else inside prepareUpload(), the workflow every format shares.");

    for (const auto& [name, bytes] : std::vector<std::pair<std::string, std::string>>{
             {"lecture-notes.pdf", samples::pdf(12, "L")},
             {"essay.txt", samples::text(500)},
             {"poster.png", samples::png(800, 600)}}) {
        const DocumentWorkflow& workflow = service.workflows().select(name);
        const PreparedDocument prepared = workflow.prepare({name, bytes});
        r.refactoredLog.push_back("select(\"" + name + "\") -> " + workflow.name() + "; prepare() called createDocument() -> " +
                                  prepared.product + ", " + n(prepared.pages) + (prepared.pages == 1 ? " page" : " pages"));
    }
    r.refactoredLog.push_back("select(\"slides.pptx\") -> " + rejection([&] { service.workflows().select("slides.pptx"); }));
    r.refactoredLog.push_back("DocumentWorkflow::prepare() was not edited to support images.");

    r.legacyChanges = {"Edit the if/else chain in prepareUpload()", "Add ImageDocument",
                       "Re-test every format because the shared workflow changed"};
    r.refactoredChanges = {"New product ImageDocument", "New creator ImageWorkflow overriding createDocument()",
                           "One routing line in WorkflowRegistry; prepare() is unchanged"};
    return r;
}

DemoResult observer(CampusPrintService&) {
    DemoResult r;
    r.problem = "PrintJob calls each screen and the log directly, so every new consumer edits PrintJob.";

    legacy::CustomerScreen customerScreen;
    legacy::OperatorScreen operatorScreen;
    legacy::ActivityLog activityLog;
    legacy::PrintJob job(1, customerScreen, operatorScreen, activityLog);
    job.changeStatus(legacy::JobStatus::Printing);
    r.legacyLog.push_back("PrintJob job(1, customerScreen, operatorScreen, activityLog);  job.changeStatus(Printing):");
    for (const auto* lines : {&customerScreen.lines, &operatorScreen.lines, &activityLog.lines})
        for (const auto& line : *lines) r.legacyLog.push_back("  " + line);
    r.legacyLog.push_back("Change request: register a dashboard.");
    r.legacyLog.push_back("  PrintJob needs a DashboardScreen& field, a fifth constructor parameter and one more update() call.");
    r.legacyLog.push_back("  Every place that constructs a PrintJob changes too. No screen can opt out without editing PrintJob.");

    EventFeed feed;
    auto log = std::make_shared<ActivityLog>();
    auto operatorView = std::make_shared<OperatorViewPublisher>(feed);
    auto customerView = std::make_shared<CustomerViewPublisher>(feed, [](int) { return std::string("S-1001"); });
    auto dashboard = std::make_shared<DashboardObserver>();
    PrintJob modern(1);
    for (const std::shared_ptr<JobObserver>& o : std::vector<std::shared_ptr<JobObserver>>{log, operatorView, customerView, dashboard})
        modern.subscribe(o);
    r.refactoredLog.push_back("PrintJob job(1); subscribe(ActivityLog, OperatorViewPublisher, CustomerViewPublisher, DashboardObserver)");
    modern.changeStatus(JobStatus::Printing);
    for (const auto& event : feed.since(0)) r.refactoredLog.push_back("  [" + event.channel + "] " + event.message);
    r.refactoredLog.push_back("  ActivityLog entries: " + n(static_cast<long long>(log->entries().size())) +
                              ", Dashboard started: " + n(dashboard->snapshot().started));
    const long long seen = feed.latestSequence();
    modern.unsubscribe(customerView);
    modern.changeStatus(JobStatus::Completed);
    r.refactoredLog.push_back("unsubscribe(CustomerViewPublisher); changeStatus(Completed):");
    for (const auto& event : feed.since(seen)) r.refactoredLog.push_back("  [" + event.channel + "] " + event.message);
    r.refactoredLog.push_back("  The customer view received nothing; Dashboard completed: " + n(dashboard->snapshot().completed));
    r.refactoredLog.push_back("changeStatus(Printing) on a completed job -> " +
                              rejection([&] { modern.changeStatus(JobStatus::Printing); }));
    {
        PrintJob other(2);
        {
            auto closedView = std::make_shared<DashboardObserver>();
            other.subscribe(closedView);
        }  // the view closes; the job holds only a weak_ptr
        other.changeStatus(JobStatus::Printing);
        r.refactoredLog.push_back("A subscriber destroyed while subscribed is skipped: live observers on job 2 = " +
                                  n(static_cast<long long>(other.observerCount())));
    }

    r.legacyChanges = {"Edit PrintJob: new field, constructor parameter and update() call",
                       "Edit every PrintJob construction site", "Unsubscribing needs another edit to PrintJob"};
    r.refactoredChanges = {"New class DashboardObserver implementing JobObserver",
                           "Register it with the job (one subscribe call); PrintJob does not change"};
    return r;
}

DemoResult singleton(CampusPrintService& service) {
    DemoResult r;
    r.problem = "Modules create their own PrintQueue objects, so a submitted job never reaches the operator.";

    legacy::PrintQueue customerQueue;
    legacy::PrintQueue operatorQueue;
    customerQueue.enqueue(101);
    r.legacyLog.push_back("PrintQueue customerQueue;  PrintQueue operatorQueue;");
    r.legacyLog.push_back("customerQueue.enqueue(101) -> customerQueue holds " + n(static_cast<long long>(customerQueue.pendingCount())) + " job");
    r.legacyLog.push_back(std::string("operatorQueue.takeNext() -> ") + (operatorQueue.takeNext() ? "a job" : "nothing; job 101 is invisible to the operator"));
    r.legacyLog.push_back(std::string("&customerQueue == &operatorQueue -> ") + (&customerQueue == &operatorQueue ? "true" : "false"));
    r.legacyLog.push_back("No mutex: two threads enqueuing at once can corrupt the std::queue.");

    auto& customerModule = PrintQueue::instance();
    auto& operatorModule = PrintQueue::instance();
    r.refactoredLog.push_back("auto& customerQueue = PrintQueue::instance();  auto& operatorQueue = PrintQueue::instance();");
    r.refactoredLog.push_back(std::string("&customerQueue == &operatorQueue -> ") +
                              (&customerModule == &operatorModule ? "true" : "false") + " (" + address(&customerModule) + ")");
    r.refactoredLog.push_back(std::string("std::is_copy_constructible_v<PrintQueue> -> ") +
                              (std::is_copy_constructible_v<PrintQueue> ? "true" : "false") + "; copies cannot be made by accident");

    const int documentId = service.prepareDocument({"singleton-demo.txt", samples::text(20)}, "V-3001").id;
    const int quoteId = service.createQuote(documentId, "V-3001", {1, {}}).id;
    const JobView job = service.submitJob(quoteId, "V-3001");
    r.refactoredLog.push_back("Customer module: CampusPrintService::submitJob() -> job #" + n(job.id) + " enqueued");
    std::string ids;
    for (const int id : operatorModule.pendingIds()) ids += (ids.empty() ? "" : ", ") + n(id);
    r.refactoredLog.push_back("Operator module: operatorQueue.pendingIds() -> [" + ids + "]; job #" + n(job.id) + " is visible");
    r.refactoredLog.push_back("Job #" + n(job.id) + " (Guest visitor, 1 page) is waiting on the Operator queue screen.");

    r.legacyChanges = {"Find every module that creates a PrintQueue and thread one shared object through them by hand",
                       "Add locking separately"};
    r.refactoredChanges = {"Nothing: every module calls PrintQueue::instance() or receives the injected JobQueue&",
                           "Locking is already inside the queue"};
    return r;
}

}  // namespace

const std::vector<DemoInfo>& demos() {
    static const std::vector<DemoInfo> list{
        {"strategy", "Strategy", "Separate customer identity from pricing behaviour",
         "A student loses eligibility; staff get a temporary promotion"},
        {"decorator", "Decorator", "Compose optional printing services", "Add a stapling extra"},
        {"factory-method", "Factory Method", "Isolate document creation", "Support image documents"},
        {"observer", "Observer", "Publish job status changes", "Register a dashboard; unsubscribe a view"},
        {"singleton", "Singleton", "Share the backend queue safely",
         "Submit and process through different modules using the shared queue"},
    };
    return list;
}

DemoResult runDemo(const std::string& id, CampusPrintService& service) {
    DemoResult result;
    if (id == "strategy") result = strategy(service);
    else if (id == "decorator") result = decorator(service);
    else if (id == "factory-method") result = factoryMethod(service);
    else if (id == "observer") result = observer(service);
    else if (id == "singleton") result = singleton(service);
    else throw NotFoundError("Unknown demonstration '" + id + "'");
    for (const auto& info : demos())
        if (info.id == id) result.info = info;
    return result;
}

}  // namespace api
