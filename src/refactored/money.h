#pragma once

namespace campusprint {

using Money = long long;  // Minor currency units. Never floating point.

// Business rules (proposal, page 2).
constexpr Money kBasePerPagePerCopy = 50;
constexpr Money kLaminationPerPagePerCopy = 200;
constexpr Money kBindingPerCopy = 500;
constexpr Money kStaplingPerCopy = 25;  // change-request extension

// Bounds that keep every calculation far away from overflow.
constexpr int kMaxCopies = 1000;
constexpr int kMaxPages = 2000;
constexpr Money kMaxSubtotal = 1'000'000'000'000LL;

}  // namespace campusprint
