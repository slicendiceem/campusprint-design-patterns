#include "refactored/services.h"

#include <stdexcept>

namespace campusprint {

namespace {
void requirePositive(int value, const char* what) {
    if (value <= 0) throw std::invalid_argument(std::string("Invalid quantity: ") + what + " must be positive");
}

std::string count(int n, const char* singular, const char* pluralForm) {
    return std::to_string(n) + " " + (n == 1 ? singular : pluralForm);
}
}  // namespace

BasicPrint::BasicPrint(int p, int c) : pages(p), copies(c) {
    requirePositive(pages, "pages");
    requirePositive(copies, "copies");
}

std::vector<LineItem> BasicPrint::lineItems() const {
    return {{"Basic printing",
             count(pages, "page", "pages") + " x " + count(copies, "copy", "copies") + " x " +
                 std::to_string(kBasePerPagePerCopy),
             cost()}};
}

PrintDecorator::PrintDecorator(std::unique_ptr<PrintService> s) : inner(std::move(s)) {
    if (!inner) throw std::invalid_argument("Service is required");
}

Lamination::Lamination(std::unique_ptr<PrintService> s, int pages, int copies)
    : PrintDecorator(std::move(s)), extra(kLaminationPerPagePerCopy * pages * copies) {
    requirePositive(pages, "pages");
    requirePositive(copies, "copies");
    detail = std::to_string(pages) + " x " + std::to_string(copies) + " x " + std::to_string(kLaminationPerPagePerCopy);
}

std::vector<LineItem> Lamination::lineItems() const {
    auto items = inner->lineItems();
    items.push_back({"Lamination", detail, extra});
    return items;
}

Binding::Binding(std::unique_ptr<PrintService> s, int copies)
    : PrintDecorator(std::move(s)), extra(kBindingPerCopy * copies) {
    requirePositive(copies, "copies");
    detail = std::to_string(copies) + " x " + std::to_string(kBindingPerCopy);
}

std::vector<LineItem> Binding::lineItems() const {
    auto items = inner->lineItems();
    items.push_back({"Binding", detail, extra});
    return items;
}

Stapling::Stapling(std::unique_ptr<PrintService> s, int copies)
    : PrintDecorator(std::move(s)), extra(kStaplingPerCopy * copies) {
    requirePositive(copies, "copies");
    detail = std::to_string(copies) + " x " + std::to_string(kStaplingPerCopy);
}

std::vector<LineItem> Stapling::lineItems() const {
    auto items = inner->lineItems();
    items.push_back({"Stapling", detail, extra});
    return items;
}

}  // namespace campusprint
