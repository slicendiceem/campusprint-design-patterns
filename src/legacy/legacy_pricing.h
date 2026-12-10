// LEGACY (deliberately flawed) - pricing lives in customer subclasses.
//
// Problem: identity and pricing eligibility are fused. A student who loses eligibility must
// become a different object; a temporary staff promotion needs a new subclass; categories that
// share a policy duplicate the calculation. Fixed by the Strategy pattern (refactored/pricing.h).
#pragma once

#include <string>

namespace legacy {

class Customer {
public:
    explicit Customer(std::string n) : name(std::move(n)) {}
    virtual ~Customer() = default;
    virtual int price(int subtotal) const { return subtotal; }
    virtual std::string kind() const { return "Customer"; }
    std::string name;
};

class StudentCustomer : public Customer {
public:
    using Customer::Customer;
    int price(int subtotal) const override { return (subtotal * 90 + 50) / 100; }
    std::string kind() const override { return "StudentCustomer"; }
};

class StaffCustomer : public Customer {
public:
    using Customer::Customer;
    int price(int subtotal) const override { return (subtotal * 85 + 50) / 100; }
    std::string kind() const override { return "StaffCustomer"; }
};

// The change request "staff receive a temporary promotion" forces yet another subclass,
// and every staff member who gets it has to be re-created as a different type.
class PromotionalStaffCustomer : public StaffCustomer {
public:
    using StaffCustomer::StaffCustomer;
    int price(int subtotal) const override { return (subtotal * 80 + 50) / 100; }
    std::string kind() const override { return "PromotionalStaffCustomer"; }
};

}  // namespace legacy
