#include "refactored/pricing.h"

#include <stdexcept>

namespace campusprint {

namespace {
// Inputs are validated once here so every strategy works on a nonnegative, bounded amount.
Money checked(Money subtotal) {
    if (subtotal < 0) throw std::invalid_argument("Subtotal cannot be negative");
    if (subtotal > kMaxSubtotal) throw std::invalid_argument("Subtotal is too large");
    return subtotal;
}
}  // namespace

Money StandardPricing::apply(Money subtotal) const {
    return checked(subtotal);
}

Money StudentPricing::apply(Money subtotal) const {
    return (checked(subtotal) * 90 + 50) / 100;
}

Money StaffPricing::apply(Money subtotal) const {
    return (checked(subtotal) * 85 + 50) / 100;
}

Money PromotionPricing::apply(Money subtotal) const {
    return (checked(subtotal) * 80 + 50) / 100;
}

QuoteCalculator::QuoteCalculator(std::unique_ptr<PricingStrategy> initial) {
    setPricing(std::move(initial));
}

void QuoteCalculator::setPricing(std::unique_ptr<PricingStrategy> next) {
    if (!next) throw std::invalid_argument("Pricing is required");
    pricing = std::move(next);
}

}  // namespace campusprint
