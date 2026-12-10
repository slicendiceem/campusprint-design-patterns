// Registry of optional finishing services. It owns the business rules the Decorator pattern does
// not enforce: unknown extras, duplicates and unsupported combinations are rejected here, and the
// decorators are applied in one canonical order so descriptions are stable.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "refactored/services.h"

namespace campusprint {

struct ExtraOption {
    std::string key;         // "lamination"
    std::string label;       // "Lamination"
    std::string className;   // "Lamination" (decorator class, shown in the pattern trace)
    std::string priceNote;   // "200 per page per copy"
    std::vector<std::string> incompatibleWith;
    std::function<std::unique_ptr<PrintService>(std::unique_ptr<PrintService>, int pages, int copies)> wrap;
};

class ExtrasCatalog {
public:
    ExtrasCatalog();  // lamination, binding, stapling

    void add(ExtraOption option);
    const std::vector<ExtraOption>& options() const { return options_; }
    const ExtraOption& option(const std::string& key) const;  // throws std::invalid_argument

    // Returns the requested keys in catalog order; throws std::invalid_argument for unknown,
    // duplicate or incompatible extras.
    std::vector<std::string> validate(const std::vector<std::string>& requested) const;

    // BasicPrint wrapped by one decorator per validated extra.
    std::unique_ptr<PrintService> build(int pages, int copies, const std::vector<std::string>& requested) const;

private:
    std::vector<ExtraOption> options_;
};

}  // namespace campusprint
