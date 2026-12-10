#include "legacy/legacy_documents.h"

#include <cctype>
#include <stdexcept>

namespace legacy {

void PdfDocument::validate() const {
    if (bytes.rfind("%PDF-", 0) != 0) throw std::invalid_argument("Not a PDF");
    if (pageCount() == 0) throw std::invalid_argument("PDF has no pages");
}

int PdfDocument::pageCount() const {
    int pages = 0;
    std::size_t pos = 0;
    while ((pos = bytes.find("/Type", pos)) != std::string::npos) {
        pos += 5;
        while (pos < bytes.size() && std::isspace(static_cast<unsigned char>(bytes[pos]))) ++pos;
        if (bytes.compare(pos, 5, "/Page") == 0 &&
            (pos + 5 >= bytes.size() || !std::isalnum(static_cast<unsigned char>(bytes[pos + 5]))))
            ++pages;
    }
    return pages;
}

std::string PdfDocument::renderPreview() const {
    return "PDF with " + std::to_string(pageCount()) + " pages";
}

void TextDocument::validate() const {
    if (bytes.empty()) throw std::invalid_argument("Empty text");
    if (bytes.find('\0') != std::string::npos) throw std::invalid_argument("Binary data in text");
}

int TextDocument::pageCount() const {
    int printedLines = 0;
    int width = 0;
    bool lineOpen = false;
    auto closeLine = [&] {
        printedLines += width == 0 ? 1 : (width + 79) / 80;
        width = 0;
        lineOpen = false;
    };
    for (const unsigned char c : bytes) {
        if (c == '\n') {
            closeLine();
            continue;
        }
        lineOpen = true;
        if (c != '\r' && (c & 0xC0) != 0x80) ++width;
    }
    if (lineOpen) closeLine();
    const int pages = (printedLines + 49) / 50;
    return pages < 1 ? 1 : pages;
}

std::string TextDocument::renderPreview() const {
    return bytes.substr(0, bytes.find('\n'));
}

PreparedDocument prepareUpload(const Upload& upload) {
    std::unique_ptr<Document> document;
    if (upload.format == Format::Pdf)
        document = std::make_unique<PdfDocument>(upload);
    else if (upload.format == Format::Text)
        document = std::make_unique<TextDocument>(upload);
    else
        throw std::invalid_argument("Unsupported format");

    document->validate();
    return {document->pageCount(), document->renderPreview()};
}

}  // namespace legacy
