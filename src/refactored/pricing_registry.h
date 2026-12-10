// Application configuration for the Strategy pattern: which policy each customer category uses.
// Strategy does not remove integration work; a new policy is registered here once and can then
// be assigned to any category at runtime without creating customer subclasses.
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "refactored/pricing.h"

namespace campusprint {

enum class CustomerCategory { Standard, Student, Staff };

std::string toString(CustomerCategory category);
CustomerCategory parseCategory(const std::string& text);  // throws std::invalid_argument
const std::vector<CustomerCategory>& allCategories();

class PricingRegistry {
public:
    using Factory = std::function<std::unique_ptr<PricingStrategy>()>;

    struct StrategyInfo {
        std::string key;
        std::string label;
    };

    PricingRegistry();  // registers standard, student, staff and promotion policies

    void registerStrategy(const std::string& key, Factory factory);
    void assign(CustomerCategory category, const std::string& strategyKey);
    std::string assignedKey(CustomerCategory category) const;
    std::unique_ptr<PricingStrategy> selectPricing(CustomerCategory category) const;
    std::vector<StrategyInfo> strategies() const;

private:
    std::vector<std::pair<std::string, Factory>> factories_;  // registration order
    std::map<CustomerCategory, std::string> assignments_;

    const Factory& factory(const std::string& key) const;
};

}  // namespace campusprint
