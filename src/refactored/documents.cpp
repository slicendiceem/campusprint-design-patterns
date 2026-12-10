#include "refactored/documents.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace campusprint {

namespace {

bool isNameChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0;
}

std::string pluralPages(int pages) {
    return std::to_string(pages) + (pages == 1 ? " page" : " pages");
}

// Returns false on malformed UTF-8 (overlongs and surrogates are not checked: preview only).
bool isValidUtf8(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        int continuation = 0;
        if (c < 0x80) continuation = 0;
        else if ((c & 0xE0) == 0xC0) continuation = 1;
        else if ((c & 0xF0) == 0xE0) continuation = 2;
        else if ((c & 0xF8) == 0xF0) continuation = 3;
        else return false;
        if (i + static_cast<std::size_t>(continuation) >= s.size()) return false;  // truncated sequence
        for (int k = 1; k <= continuation; ++k) {
            if ((static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]) & 0xC0) != 0x80) return false;
        }
        i += static_cast<std::size_t>(continuation) + 1;
    }
    return true;
}

// Number of code points in a UTF-8 string (counts every non-continuation byte).
int codePoints(const std::string& s) {
    int count = 0;
    for (const unsigned char c : s)
        if ((c & 0xC0) != 0x80) ++count;
    return count;
}

// First `limit` code points of s.
std::string truncateCodePoints(const std::string& s, int limit) {
    int seen = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) {
            if (seen == limit) return s.substr(0, i) + "...";
            ++seen;
        }
    }
    return s;
}

std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        start = end + 1;
    }
    return lines;
}

unsigned readBigEndian32(const std::string& bytes, std::size_t offset) {
    unsigned value = 0;
    for (std::size_t i = 0; i < 4; ++i) value = (value << 8) | static_cast<unsigned char>(bytes[offset + i]);
    return value;
}

const std::string kPngSignature("\x89PNG\r\n\x1a\n", 8);
const std::string kJpegSignature("\xFF\xD8\xFF", 3);

}  // namespace

// ---------- PdfDocument ----------

void PdfDocument::validate() const {
    if (bytes.rfind("%PDF-", 0) != 0) throw std::invalid_argument("File is not a PDF (missing %PDF- header)");
    if (pageCount() == 0)
        throw std::invalid_argument("PDF has no readable pages (the simulated reader looks for /Type /Page objects)");
}

int PdfDocument::pageCount() const {
    int pages = 0;
    std::size_t pos = 0;
    while ((pos = bytes.find("/Type", pos)) != std::string::npos) {
        pos += 5;
        std::size_t cursor = pos;
        while (cursor < bytes.size() && std::isspace(static_cast<unsigned char>(bytes[cursor]))) ++cursor;
        if (bytes.compare(cursor, 5, "/Page") == 0 &&
            (cursor + 5 >= bytes.size() || !isNameChar(bytes[cursor + 5]))) {
            ++pages;
        }
    }
    return pages;
}

std::string PdfDocument::renderPreview() const {
    const std::size_t lineEnd = bytes.find_first_of("\r\n");
    std::string version = bytes.substr(5, std::min<std::size_t>(lineEnd == std::string::npos ? 3 : lineEnd - 5, 8));
    return "Simulated PDF preview: " + pluralPages(pageCount()) + ", PDF version " + version +
           ". Placeholder only, not a rendered page.";
}

// ---------- TextDocument ----------

void TextDocument::validate() const {
    if (bytes.find_first_not_of(" \t\r\n") == std::string::npos) throw std::invalid_argument("Text document is empty");
    if (bytes.find('\0') != std::string::npos)
        throw std::invalid_argument("Text document contains binary data (NUL bytes)");
    if (!isValidUtf8(bytes)) throw std::invalid_argument("Text document is not valid UTF-8");
}

int TextDocument::pageCount() const {
    int printedLines = 0;
    for (const auto& line : splitLines(bytes)) {
        const int width = codePoints(line);
        printedLines += width == 0 ? 1 : (width + kColumns - 1) / kColumns;
    }
    return std::max(1, (printedLines + kLinesPerPage - 1) / kLinesPerPage);
}

std::string TextDocument::renderPreview() const {
    const auto lines = splitLines(bytes);
    std::string preview;
    const std::size_t shown = std::min<std::size_t>(lines.size(), 6);
    for (std::size_t i = 0; i < shown; ++i) preview += truncateCodePoints(lines[i], kColumns) + "\n";
    if (lines.size() > shown) preview += "... (" + std::to_string(lines.size() - shown) + " more lines)\n";
    return preview;
}

// ---------- ImageDocument ----------

void ImageDocument::validate() const {
    const bool png = bytes.rfind(kPngSignature, 0) == 0 && bytes.size() >= 24 && bytes.compare(12, 4, "IHDR") == 0;
    const bool jpeg = bytes.rfind(kJpegSignature, 0) == 0;
    if (!png && !jpeg) throw std::invalid_argument("Image is not a PNG or JPEG file");
}

std::string ImageDocument::renderPreview() const {
    if (bytes.rfind(kPngSignature, 0) == 0) {
        return "PNG image " + std::to_string(readBigEndian32(bytes, 16)) + " x " +
               std::to_string(readBigEndian32(bytes, 20)) + " px, printed on 1 page (simulated preview).";
    }
    return "JPEG image, printed on 1 page (simulated preview).";
}

// ---------- WorkflowRegistry ----------

std::string extensionOf(const std::string& fileName) {
    const std::size_t dot = fileName.find_last_of('.');
    if (dot == std::string::npos || dot + 1 == fileName.size()) return "";
    std::string ext = fileName.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    return ext;
}

WorkflowRegistry WorkflowRegistry::withDefaultWorkflows() {
    WorkflowRegistry registry;
    registry.add({"pdf"}, std::make_shared<PdfWorkflow>());
    registry.add({"txt"}, std::make_shared<TextWorkflow>());
    // Change request: image support = new product + new creator + this one registration line.
    registry.add({"png", "jpg", "jpeg"}, std::make_shared<ImageWorkflow>());
    return registry;
}

void WorkflowRegistry::add(const std::vector<std::string>& extensions, std::shared_ptr<DocumentWorkflow> workflow) {
    if (!workflow) throw std::invalid_argument("Workflow is required");
    for (const auto& ext : extensions) byExtension_[ext] = workflow;
}

const DocumentWorkflow& WorkflowRegistry::select(const std::string& fileName) const {
    const std::string ext = extensionOf(fileName);
    const auto it = byExtension_.find(ext);
    if (it == byExtension_.end()) {
        throw std::invalid_argument("Unsupported format" + (ext.empty() ? std::string(" (file has no extension)")
                                                                         : " '." + ext + "'"));
    }
    return *it->second;
}

std::vector<std::string> WorkflowRegistry::extensions() const {
    std::vector<std::string> result;
    for (const auto& [ext, workflow] : byExtension_) result.push_back(ext);
    return result;
}

}  // namespace campusprint
