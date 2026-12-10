# CampusPrint

A university printing application, built twice: once as a **legacy** design with five
change-related design problems, and once **refactored** with five design patterns.
Software Design Patterns coursework.

| Team member  | ID        |
| ------------ | --------- |
| Ahmed Hatem  | 192200057 |
| Ahmed Waleed | 192200126 |
| Karim Hisham | 192200052 |
| Osama Mohamed | 192200111 |

Customers upload a document, choose copies and finishing extras, get a quote and submit a job.
An operator processes jobs from one shared queue while subscribed views receive status updates.
All business logic is C++20. The browser UI only displays what the backend returns.

## Run it

Requirements: `g++` with C++20 support (tested with g++ 15) and GNU `make`, on Linux or macOS.
No third-party libraries.

```bash
make            # builds build/campusprint, build/campusprint_legacy, build/campusprint_tests
make test       # runs the 79 tests, including the 9 acceptance checks from the proposal
make run        # starts the app at http://localhost:8080
make legacy     # runs the legacy baseline as a console program
```

Pick an account in the header (a simulated sign-in). Customers (two students, a staff member and
a guest) get **New print job** and **My jobs**; the **Print room operator** gets **Operator queue**.
Both get **Demonstration**, which runs the legacy and refactored code for each pattern side by side
and applies the proposal's change request to both.

The backend enforces the roles, not just the UI: every request carries the account in an `X-User`
header, and only the operator can start or finish jobs, change pricing or see the queue, while a
customer can only reach their own documents, quotes, jobs and notifications.

## Patterns

| Pattern        | Legacy problem (`src/legacy/`)                         | Refactored roles (`src/refactored/`)                                                  |
| -------------- | ------------------------------------------------------ | ------------------------------------------------------------------------------------- |
| Strategy       | Pricing lives in `Customer` subclasses                  | `QuoteCalculator` (context), `PricingStrategy`, `Standard/Student/Staff/PromotionPricing` |
| Decorator      | One class per combination of extras                     | `PrintService`, `BasicPrint`, `PrintDecorator`, `Lamination`, `Binding`, `Stapling`     |
| Factory Method | `prepareUpload()` picks the class with if/else          | `DocumentWorkflow::prepare()` + `createDocument()`, `Pdf/Text/ImageWorkflow`           |
| Observer       | `PrintJob` calls every screen directly                  | `PrintJob` (subject), `JobObserver`, `ActivityLog`, view publishers, `DashboardObserver` |
| Singleton      | Each module creates its own `PrintQueue`                | `PrintQueue::instance()`, behind the `JobQueue` interface                              |

`CampusPrintService` (`src/refactored/campus_print_service.cpp`) is where they meet: Factory
Method prepares the document, Decorator assembles extras, Strategy prices the result, Singleton
supplies the queue and Observer reports status changes.

Change-request extensions (proposal, page 14), each added without editing existing workflow classes:
`PromotionPricing`, `Stapling`, `ImageDocument` + `ImageWorkflow`, `DashboardObserver`.

## Business rules

| Rule             | Value                                         |
| ---------------- | --------------------------------------------- |
| Base printing    | 50 units per page per copy                    |
| Lamination       | 200 units per page per copy                   |
| Binding          | 500 units per copy                            |
| Stapling         | 25 units per copy, not combinable with binding |
| Student / staff  | 10% / 15% off the subtotal                    |
| Rounding         | `(subtotal * (100 - p) + 50) / 100`           |
| Limits           | 1–1,000 copies, 1–2,000 pages, 8 MiB upload   |

Page counting is simulated, as the proposal allows: text is 50 lines per page (80-column wrap),
PDFs count `/Type /Page` objects after a `%PDF-` header, images are one page.

## Layout

```
src/common/       JSON, base64, minimal HTTP server (POSIX sockets)
src/legacy/       the flawed baseline + LegacyPrintShop
src/refactored/   pattern classes, repository, CampusPrintService
src/api/          HTTP routes, demonstrations, sample documents
src/apps/         server_main.cpp, legacy_main.cpp
web/              index.html, style.css, app.js
tests/            unit, service, API, legacy-equivalence and acceptance tests
docs/             design note and implementation plan
```

## HTTP API

| Method | Path                              | Operation                         |
| ------ | --------------------------------- | --------------------------------- |
| GET    | `/api/bootstrap`                  | customers, extras, samples, demos |
| POST   | `/api/documents`                  | `prepareDocument(upload)`         |
| POST   | `/api/quotes`                     | `createQuote(documentId, options)`|
| POST   | `/api/jobs`                       | `submitJob(quoteId)`              |
| GET    | `/api/jobs?customerId=`           | `listJobs(customerId)`            |
| GET    | `/api/queue`                      | `listPendingJobs()`               |
| POST   | `/api/queue/next`                 | `processNextJob()`                |
| POST   | `/api/jobs/{id}/finish`           | Printing → Completed or Failed    |
| POST   | `/api/jobs/{id}/subscriptions`    | `subscribeToJob` / unsubscribe    |
| GET    | `/api/events?since=`              | status events for the views       |
| GET    | `/api/activity`, `/api/dashboard` | observer outputs                  |
| GET/POST | `/api/pricing`                  | runtime pricing policy swap       |
| POST   | `/api/demos/{id}/run`             | legacy vs refactored demonstration|

Requests send the signed-in account as `X-User`. Operator only: the queue, starting and finishing
jobs, all jobs, activity, dashboard and pricing changes. Customer only: documents, quotes,
submitting and their own jobs.

Errors: 400 invalid input, 401 no sign-in, 403 not allowed for this account, 404 unknown
identifier, 409 rule conflict (invalid transition, double submission, starting a job while
another prints).

## Acceptance checks (proposal, page 14)

| Scenario                         | Expected                                 | Result |
| -------------------------------- | ---------------------------------------- | ------ |
| 10 pages + binding, student      | Subtotal 1,000; total 900                | Pass   |
| Same request, standard           | Total 1,000                              | Pass   |
| Add lamination, student          | Subtotal 3,000; total 2,700              | Pass   |
| PDF / unsupported format         | PDF product / backend rejection          | Pass   |
| Valid status transition          | Each registered observer gets one event  | Pass   |
| Unsubscribe / invalid transition | No later events / backend rejection      | Pass   |
| Two queue references             | Same object                              | Pass   |
| Concurrent submissions           | No lost queue entries (8 threads × 250)  | Pass   |
| Repeated dequeue                 | Each entry removed once (4 workers)      | Pass   |
