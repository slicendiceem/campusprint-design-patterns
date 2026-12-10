// DECORATOR PATTERN
//   Component:           PrintService
//   Concrete component:  BasicPrint
//   Base decorator:      PrintDecorator
//   Concrete decorators: Lamination, Binding
//                        Stapling (change-request extension: one new class, no combination classes)
//
// Each wrapper is still a PrintService. It adds its own charge and description, then delegates.
// Decorators model quotation only; which combinations are allowed is checked by ExtrasCatalog.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "refactored/money.h"

namespace campusprint {

struct LineItem {
    std::string label;
    std::string detail;
    Money amount;
};

class PrintService {
public:
    virtual ~PrintService() = default;
    virtual Money cost() const = 0;
    virtual std::string description() const = 0;
    virtual std::vector<LineItem> lineItems() const = 0;  // itemised charges for the quote preview
};

class BasicPrint : public PrintService {
    int pages, copies;

public:
    BasicPrint(int p, int c);
    Money cost() const override { return kBasePerPagePerCopy * pages * copies; }
    std::string description() const override { return "Basic printing"; }
    std::vector<LineItem> lineItems() const override;
};

class PrintDecorator : public PrintService {
protected:
    std::unique_ptr<PrintService> inner;

public:
    explicit PrintDecorator(std::unique_ptr<PrintService> s);
};

class Lamination : public PrintDecorator {
    Money extra;
    std::string detail;

public:
    Lamination(std::unique_ptr<PrintService> s, int pages, int copies);
    Money cost() const override { return inner->cost() + extra; }
    std::string description() const override { return inner->description() + " + lamination"; }
    std::vector<LineItem> lineItems() const override;
};

class Binding : public PrintDecorator {
    Money extra;
    std::string detail;

public:
    Binding(std::unique_ptr<PrintService> s, int copies);
    Money cost() const override { return inner->cost() + extra; }
    std::string description() const override { return inner->description() + " + binding"; }
    std::vector<LineItem> lineItems() const override;
};

class Stapling : public PrintDecorator {
    Money extra;
    std::string detail;

public:
    Stapling(std::unique_ptr<PrintService> s, int copies);
    Money cost() const override { return inner->cost() + extra; }
    std::string description() const override { return inner->description() + " + stapling"; }
    std::vector<LineItem> lineItems() const override;
};

}  // namespace campusprint
