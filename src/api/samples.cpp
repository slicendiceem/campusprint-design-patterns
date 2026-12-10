#include "api/samples.h"

namespace samples {

std::string pdf(int pages, const std::string& title) {
    std::string kids;
    for (int i = 0; i < pages; ++i) kids += std::to_string(3 + i) + " 0 R ";
    std::string out = "%PDF-1.7\n";
    out += "1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n";
    out += "2 0 obj << /Type /Pages /Count " + std::to_string(pages) + " /Kids [ " + kids + "] >> endobj\n";
    for (int i = 0; i < pages; ++i) {
        out += std::to_string(3 + i) + " 0 obj << /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] >> endobj\n";
    }
    out += "trailer << /Root 1 0 R /Info << /Title (" + title + ") >> >>\n%%EOF\n";
    return out;
}

std::string text(int lines) {
    std::string out;
    for (int i = 1; i <= lines; ++i) {
        out += "Line " + std::to_string(i) + ": CampusPrint sample text, one printed line per source line.\n";
    }
    return out;
}

std::string png(int width, int height) {
    auto be32 = [](unsigned value) {
        std::string bytes(4, '\0');
        for (int i = 3; i >= 0; --i) {
            bytes[static_cast<std::size_t>(i)] = static_cast<char>(value & 0xFF);
            value >>= 8;
        }
        return bytes;
    };
    std::string out("\x89PNG\r\n\x1a\n", 8);
    out += be32(13) + "IHDR" + be32(static_cast<unsigned>(width)) + be32(static_cast<unsigned>(height));
    out += std::string("\x08\x02\x00\x00\x00", 5);  // 8-bit RGB, default compression/filter/interlace
    out += be32(0);                                  // CRC not computed: simulated fixture
    out += be32(0) + "IEND" + be32(0);
    return out;
}

std::vector<SampleFile> catalog() {
    return {
        {"essay.txt", "Text, 500 lines = 10 pages (the proposal's worked example)", text(500)},
        {"lab-report.txt", "Text, 120 lines = 3 pages", text(120)},
        {"lecture-notes.pdf", "Simulated PDF, 12 pages", pdf(12, "Lecture notes")},
        {"thesis-draft.pdf", "Simulated PDF, 48 pages", pdf(48, "Thesis draft")},
        {"poster.png", "Simulated PNG image, 1 page (change-request format)", png(1190, 1684)},
        {"broken.pdf", "Invalid: .pdf name but no PDF header", "This is not really a PDF.\n"},
        {"slides.pptx", "Invalid: unsupported format", std::string("PK\x03\x04") + " simulated presentation"},
    };
}

}  // namespace samples
