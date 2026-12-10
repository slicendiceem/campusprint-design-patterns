# CampusPrint Implementation Plan

> Executed natively (inline) in the same session, per the user's "go ahead".

**Goal:** Working legacy + refactored CampusPrint (C++20 backend, browser UI), acceptance tests, report.
**Architecture:** One C++ process: tiny HTTP server -> ApiRouter -> CampusPrintService -> pattern classes
(pricing / services / documents / jobs / queue) + in-memory repository. Legacy code compiled in for demos
and a separate legacy CLI. UI is static HTML/CSS/JS served by the same process.
**Tech stack:** g++ 15, C++20, POSIX sockets, make. No third-party libraries.
**Spec:** `CampusPrint_Design_Patterns_Proposal.pdf`, `docs/design.md`.

## Global constraints
- Money is `using Money = long long;` minor units. Base 50/page/copy, lamination 200/page/copy,
  binding 500/copy, student 10%, staff 15%, standard 0%, rounding `(s*(100-p)+50)/100`.
- Status transitions: Queued->Printing, Printing->Completed|Failed only.
- Backend never trusts a UI price; JS never computes prices, discounts, formats or transitions.
- Limits (builder call): copies 1..1000, pages 1..2000, upload <= 8 MiB.

## Review focus
1. Non-numeric / zero / negative / huge copies -> 400 with message, no crash.
2. Empty, corrupt, or mislabelled files (`.pdf` without `%PDF-`, `.txt` with NUL bytes) -> rejected.
3. Duplicate, unknown or incompatible extras (binding+stapling) -> rejected.
4. Same quote submitted twice; unknown document/quote/job ids -> 409 / 404.
5. Pricing policy swapped after quoting -> submitted job keeps its quote snapshot.

## Tasks
1. **Common** `src/common/{json,http,base64,clock}` - Json value/parse/dump; HttpServer(port, handler)
   thread-per-connection, `Connection: close`; tests: round-trip escaping, malformed JSON throws.
2. **Strategy** `src/refactored/pricing.h` - PricingStrategy{apply,name}, Standard/Student/Staff +
   PromotionPricing(20%); QuoteCalculator; PricingRegistry(category->strategy name, settable).
   Tests: student 1000->900, staff 1000->850, swap at runtime.
3. **Decorator** `src/refactored/services.h` - PrintService{cost,description,lineItems}, BasicPrint,
   PrintDecorator, Lamination, Binding, Stapling(25/copy); ExtrasCatalog with incompatibilities.
   Tests: 10p x1 + lam + bind = 3000; duplicates/unknown/incompatible rejected.
4. **Factory Method** `src/refactored/documents.h` - Document, Pdf/Text/ImageDocument,
   DocumentWorkflow::prepare + createDocument(), Pdf/Text/ImageWorkflow, WorkflowRegistry by extension.
   Tests: PDF marker count, text 50 lines/page wrap 80, PNG/JPEG, unsupported -> invalid_argument.
5. **Observer** `src/refactored/jobs.h` - JobStatus, JobEvent{jobId,previous,status,time}, JobObserver,
   PrintJob subject with weak_ptr + snapshot; ActivityLog, Customer/OperatorViewPublisher -> EventFeed,
   DashboardObserver. Tests: one event per observer, unsubscribe stops events, invalid transition throws,
   expired observer skipped.
6. **Singleton** `src/refactored/queue.h` - JobQueue interface; PrintQueue::instance() as spec.
   Tests: same address; 8 threads x 250 enqueues -> 2000 entries; repeated dequeue removes once.
7. **Service + repository** `src/refactored/{repository,campus_print_service}` - prepareDocument,
   createQuote, submitJob, listJobs, listPendingJobs, processNextJob, subscribe/unsubscribe,
   setPricingPolicy. Tests: review-focus items 1-5, end-to-end flow.
8. **Legacy** `src/legacy/*` + `legacy_main.cpp` - flawed designs + LegacyPrintShop baseline.
   Test: legacy and refactored totals equal over category x extras grid.
9. **API + demos** `src/api/{api_router,demonstrations,samples}` + `src/main.cpp` - routes in README.
10. **UI** `web/{index.html,style.css,app.js}` - 5 screens, polling `/api/events`.
11. **Docs** README + report (Claude Doc) with diagrams and real test output.
