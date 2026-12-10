// Side-by-side demonstrations for the Demonstration screen: each one runs the legacy code and
// the refactored code for one pattern, then applies the proposal's change request to both.
#pragma once

#include <string>
#include <vector>

#include "refactored/campus_print_service.h"

namespace api {

struct DemoInfo {
    std::string id;
    std::string pattern;
    std::string title;
    std::string changeRequest;
};

struct DemoResult {
    DemoInfo info;
    std::string problem;
    std::vector<std::string> legacyLog;
    std::vector<std::string> refactoredLog;
    std::vector<std::string> legacyChanges;      // what the change request forces in the legacy code
    std::vector<std::string> refactoredChanges;  // what it needs in the refactored code
};

const std::vector<DemoInfo>& demos();

// Throws campusprint::NotFoundError for an unknown id. The Singleton demo submits one real
// 1-page job for the guest customer so it can be processed on the Operator screen.
DemoResult runDemo(const std::string& id, campusprint::CampusPrintService& service);

}  // namespace api
