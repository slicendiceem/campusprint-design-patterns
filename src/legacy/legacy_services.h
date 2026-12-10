// LEGACY (deliberately flawed) - one class per combination of optional services.
//
// Problem: with n independent yes/no extras there are up to 2^n classes per base service.
// Adding stapling would need StapledPrint, LaminatedStapledPrint, ... plus edits to makePrint().
// The flag-based alternative centralises every extra in one cost() method instead.
// Fixed by the Decorator pattern (refactored/services.h).
#pragma once

#include <memory>
#include <string>

namespace legacy {

class BasicPrint {
public:
    BasicPrint(int p, int c) : pages(p), copies(c) {}
    virtual ~BasicPrint() = default;
    virtual int cost() const { return 50 * pages * copies; }
    virtual std::string description() const { return "Basic printing"; }

protected:
    int pages, copies;
};

class LaminatedPrint : public BasicPrint {
public:
    using BasicPrint::BasicPrint;
    int cost() const override { return 50 * pages * copies + 200 * pages * copies; }
    std::string description() const override { return "Basic printing + lamination"; }
};

class BoundPrint : public BasicPrint {
public:
    using BasicPrint::BasicPrint;
    int cost() const override { return 50 * pages * copies + 500 * copies; }
    std::string description() const override { return "Basic printing + binding"; }
};

class LaminatedBoundPrint : public BasicPrint {
public:
    using BasicPrint::BasicPrint;
    int cost() const override { return 50 * pages * copies + 200 * pages * copies + 500 * copies; }
    std::string description() const override { return "Basic printing + lamination + binding"; }
};

// Every new extra adds a parameter and another branch to this selector.
inline std::unique_ptr<BasicPrint> makePrint(int pages, int copies, bool laminate, bool bind) {
    if (laminate && bind) return std::make_unique<LaminatedBoundPrint>(pages, copies);
    if (laminate) return std::make_unique<LaminatedPrint>(pages, copies);
    if (bind) return std::make_unique<BoundPrint>(pages, copies);
    return std::make_unique<BasicPrint>(pages, copies);
}

// Flag-based alternative: one class, but every new option adds a field and a branch.
class FlagPrintOrder {
public:
    FlagPrintOrder(int p, int c, bool l, bool b) : pages(p), copies(c), laminated(l), bound(b) {}
    int cost() const {
        int result = 50 * pages * copies;
        if (laminated) result += 200 * pages * copies;
        if (bound) result += 500 * copies;
        // Every new option adds another field and branch.
        return result;
    }

private:
    int pages, copies;
    bool laminated, bound;
};

}  // namespace legacy
