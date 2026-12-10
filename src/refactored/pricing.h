// STRATEGY PATTERN
//   Context:             QuoteCalculator
//   Strategy interface:  PricingStrategy
//   Concrete strategies: StandardPricing, StudentPricing, StaffPricing
//                        PromotionPricing (change-request extension: added without touching the others)
//
// Pricing behaviour is an object the calculator *has*, not something a Customer *is*.
// A customer's identity never changes when their pricing policy changes.
#pragma once

#include <memory>
#include <string>

#include "refactored/money.h"

namespace campusprint {

class PricingStrategy {
public:
    virtual ~PricingStrategy() = default;
    virtual Money apply(Money subtotal) const = 0;
    virtual std::string name() const = 0;
};

class StandardPricing : public PricingStrategy {
public:
    Money apply(Money subtotal) const override;
    std::string name() const override { return "Standard pricing"; }
};

class StudentPricing : public PricingStrategy {
public:
    Money apply(Money subtotal) const override;  // 10% off
    std::string name() const override { return "Student pricing (10% off)"; }
};

class StaffPricing : public PricingStrategy {
public:
    Money apply(Money subtotal) const override;  // 15% off
    std::string name() const override { return "Staff pricing (15% off)"; }
};

class PromotionPricing : public PricingStrategy {
public:
    Money apply(Money subtotal) const override;  // 20% off, temporary promotion
    std::string name() const override { return "Promotion pricing (20% off)"; }
};

class QuoteCalculator {
    std::unique_ptr<PricingStrategy> pricing;

public:
    explicit QuoteCalculator(std::unique_ptr<PricingStrategy> initial);
    void setPricing(std::unique_ptr<PricingStrategy> next);
    Money total(Money subtotal) const { return pricing->apply(subtotal); }
    std::string pricingName() const { return pricing->name(); }
};

}  // namespace campusprint
