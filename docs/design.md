# CampusPrint implementation design (approved 2026-12-10)

Source spec: `CampusPrint_Design_Patterns_Proposal.pdf` (14 pages).
Team: Ahmed Hatem (192200057), Ahmed Waleed (192200126), Karim Hisham (192200052), Osama Mohamed (192200111).

## Intent
Coursework deliverable: implement the CampusPrint proposal as a working C++ application
with a legacy baseline and a refactored version using Strategy, Decorator, Factory Method,
Observer and Singleton, plus a report.

## Goals
- All 10 functional scope items from spec p.2, business rules exactly as specified (integer money).
- Legacy and refactored versions, both runnable from the Demonstration screen.
- All 9 acceptance checks from spec p.14 automated as C++ tests.
- Change-request demo: runtime pricing swap, new finishing decorator, image document
  product + creator, new dashboard observer, submit/process through different modules.
- Report covering the "suggested submission package".

## Non-goals
Real payments, printer drivers, production PDF parsing, authentication, persistence,
distributed deployment.

## Approach (picked)
Single C++20 backend process, no third-party dependencies:
- Hand-written minimal HTTP/1.1 server over POSIX sockets + small JSON value/serializer/parser.
- Serves static UI from `web/` and JSON API under `/api/`.
- Alternatives rejected: cpp-httplib/nlohmann (needs downloads), CLI-only (spec asks for UI).

## Layout
- `src/common/`   Money type, JSON, HTTP server, base64.
- `src/legacy/`   Flawed designs (customer subclasses, combination classes, if/else document
                  creation, PrintJob calling screens directly, independent queues).
- `src/refactored/` pricing (Strategy), services (Decorator), documents (Factory Method),
                  jobs (Observer), queue (Singleton), repository, CampusPrintService.
- `src/api/`      Request handlers mapping HTTP routes to service operations + demonstrations.
- `web/`          index.html, style.css, app.js (5 screens from spec p.3).
- `tests/`        Acceptance tests (no framework; small assert macros).

## Builder calls (made by Claude)
- Text pages = ceil(wrapped lines / 50), wrap at 80 columns. PDF pages = count of
  `/Type /Page` markers (not `/Pages`), file must begin `%PDF-`. Image = 1 page,
  PNG/JPEG magic bytes. All labelled as simulated.
- New extra for change request: Stapling, 25 units per copy; Stapling + Binding rejected.
- Image document format added as change-request extension.
- New observer: DashboardObserver (status counts).
- Customer category is a simulated identity selection on a fixed customer list.
- Report written as a Claude Doc (exportable to PDF/Word) plus README in the repo.
