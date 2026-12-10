// Legacy baseline, console edition: shows the old design working end to end, then shows where
// each change request from the proposal hurts.  Run with: make legacy
#include <iostream>

#include "api/samples.h"
#include "legacy/legacy_print_shop.h"

int main() {
    using namespace legacy;
    LegacyPrintShop shop;
    const StudentCustomer mariam("Mariam");
    const StaffCustomer hany("Dr. Hany");
    const Customer guest("Guest");

    std::cout << "=== CampusPrint LEGACY baseline ===\n\n";
    const Upload essay{"essay.txt", Format::Text, samples::text(500)};
    for (const Customer* customer : {static_cast<const Customer*>(&mariam), static_cast<const Customer*>(&hany), &guest}) {
        const auto q = shop.quote(essay, 1, false, true, *customer);
        std::cout << customer->kind() << " " << customer->name << ": " << q.pages << " pages, " << q.description
                  << ", subtotal " << q.subtotal << ", total " << q.total << "\n";
    }

    const auto quote = shop.quote(essay, 1, true, true, mariam);
    std::cout << "\nMariam adds lamination: subtotal " << quote.subtotal << ", total " << quote.total << "\n";
    const int jobId = shop.submit(quote, mariam);
    std::cout << "Submitted job #" << jobId << "; pending jobs: " << shop.pendingCount() << "\n";
    shop.processNext();
    shop.finish(jobId, true);
    for (const auto& line : shop.customerScreen().lines) std::cout << "  " << line << "\n";
    for (const auto& line : shop.operatorScreen().lines) std::cout << "  " << line << "\n";
    for (const auto& line : shop.activityLog().lines) std::cout << "  " << line << "\n";

    std::cout << "\n=== Change requests that the legacy design resists ===\n";
    try {
        shop.quote({"poster.png", Format::Image, samples::png(800, 600)}, 1, false, false, guest);
    } catch (const std::exception& error) {
        std::cout << "Image upload: " << error.what() << " (prepareUpload's if/else must be edited)\n";
    }
    PrintQueue customerQueue;
    PrintQueue operatorQueue;
    customerQueue.enqueue(101);
    std::cout << "Two PrintQueue objects: operator sees " << operatorQueue.pendingCount()
              << " jobs after the customer queued one\n";
    std::cout << "Staff promotion: needs subclass PromotionalStaffCustomer -> price(1000) = "
              << PromotionalStaffCustomer("Dr. Hany").price(1000) << "\n";
    std::cout << "Dashboard consumer: PrintJob's constructor and changeStatus() must be edited\n";
    std::cout << "Stapling extra: 4 more combination classes and a new makePrint() parameter\n";
    return 0;
}
