// Fixture documents for the UI's "use a sample" list, the demonstrations and the tests.
// The PDF and PNG builders produce minimal *simulated* files that the simplified readers accept.
#pragma once

#include <string>
#include <vector>

namespace samples {

std::string pdf(int pages, const std::string& title);
std::string text(int lines);
std::string png(int width, int height);

struct SampleFile {
    std::string name;
    std::string note;
    std::string bytes;
};

std::vector<SampleFile> catalog();

}  // namespace samples
