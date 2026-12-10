#include "refactored/pricing_registry.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace campusprint {

std::string toString(CustomerCategory category) {
    switch (category) {
        case CustomerCategory::Standard: return "Standard";
        case CustomerCategory::Student: return "Student";
        case CustomerCategory::Staff: return "Staff";
    }
    return "Standard";
}

CustomerCategory parseCategory(const std::string& text) {
    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
    if (lower == "standard") return CustomerCategory::Standard;
    if (lower == "student") return CustomerCategory::Student;
    if (lower == "staff") return CustomerCategory::Staff;
    throw std::invalid_argument("Unknown customer category '" + text + "'");
}

const std::vector<CustomerCategory>& allCategories() {
    static const std::vector<CustomerCategory> categories{CustomerCategory::Standard, CustomerCategory::Student,
                                                          CustomerCategory::Staff};
    return categories;
}

PricingRegistry::PricingRegistry() {
    registerStrategy("standard", [] { return std::make_unique<StandardPricing>(); });
    registerStrategy("student", [] { return std::make_unique<StudentPricing>(); });
    registerStrategy("staff", [] { return std::make_unique<StaffPricing>(); });
    registerStrategy("promotion", [] { return std::make_unique<PromotionPricing>(); });
    assign(CustomerCategory::Standard, "standard");
    assign(CustomerCategory::Student, "student");
    assign(CustomerCategory::Staff, "staff");
}

void PricingRegistry::registerStrategy(const std::string& key, Factory factory) {
    if (!factory) throw std::invalid_argument("Pricing factory is required");
    for (auto& [existing, slot] : factories_) {
        if (existing == key) {
            slot = std::move(factory);
            return;
        }
    }
    factories_.emplace_back(key, std::move(factory));
}

const PricingRegistry::Factory& PricingRegistry::factory(const std::string& key) const {
    for (const auto& [existing, slot] : factories_)
        if (existing == key) return slot;
    throw std::invalid_argument("Unknown pricing policy '" + key + "'");
}

void PricingRegistry::assign(CustomerCategory category, const std::string& strategyKey) {
    factory(strategyKey);  // validates the key
    assignments_[category] = strategyKey;
}

std::string PricingRegistry::assignedKey(CustomerCategory category) const {
    return assignments_.at(category);
}

std::unique_ptr<PricingStrategy> PricingRegistry::selectPricing(CustomerCategory category) const {
    return factory(assignedKey(category))();
}

std::vector<PricingRegistry::StrategyInfo> PricingRegistry::strategies() const {
    std::vector<StrategyInfo> result;
    for (const auto& [key, make] : factories_) result.push_back({key, make()->name()});
    return result;
}

}  // namespace campusprint
