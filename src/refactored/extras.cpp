#include "refactored/extras.h"

#include <algorithm>
#include <stdexcept>

namespace campusprint {

ExtrasCatalog::ExtrasCatalog() {
    add({"lamination", "Lamination", "Lamination", "200 per page per copy", {},
         [](std::unique_ptr<PrintService> s, int pages, int copies) {
             return std::make_unique<Lamination>(std::move(s), pages, copies);
         }});
    add({"binding", "Binding", "Binding", "500 per copy", {"stapling"},
         [](std::unique_ptr<PrintService> s, int, int copies) {
             return std::make_unique<Binding>(std::move(s), copies);
         }});
    // Change request: one new decorator + one registration. No existing class changes.
    add({"stapling", "Stapling", "Stapling", "25 per copy", {"binding"},
         [](std::unique_ptr<PrintService> s, int, int copies) {
             return std::make_unique<Stapling>(std::move(s), copies);
         }});
}

void ExtrasCatalog::add(ExtraOption option) {
    if (!option.wrap) throw std::invalid_argument("Extra '" + option.key + "' needs a decorator factory");
    options_.push_back(std::move(option));
}

const ExtraOption& ExtrasCatalog::option(const std::string& key) const {
    for (const auto& option : options_)
        if (option.key == key) return option;
    throw std::invalid_argument("Unsupported extra '" + key + "'");
}

std::vector<std::string> ExtrasCatalog::validate(const std::vector<std::string>& requested) const {
    for (std::size_t i = 0; i < requested.size(); ++i) {
        const ExtraOption& current = option(requested[i]);
        for (std::size_t j = 0; j < i; ++j) {
            if (requested[j] == requested[i]) throw std::invalid_argument("Duplicate extra '" + requested[i] + "'");
        }
        for (const auto& other : requested) {
            if (std::find(current.incompatibleWith.begin(), current.incompatibleWith.end(), other) !=
                current.incompatibleWith.end()) {
                throw std::invalid_argument(current.label + " cannot be combined with " + option(other).label);
            }
        }
    }
    std::vector<std::string> ordered;
    for (const auto& option : options_) {
        if (std::find(requested.begin(), requested.end(), option.key) != requested.end()) ordered.push_back(option.key);
    }
    return ordered;
}

std::unique_ptr<PrintService> ExtrasCatalog::build(int pages, int copies,
                                                   const std::vector<std::string>& requested) const {
    std::unique_ptr<PrintService> service = std::make_unique<BasicPrint>(pages, copies);
    for (const auto& key : validate(requested)) service = option(key).wrap(std::move(service), pages, copies);
    return service;
}

}  // namespace campusprint
