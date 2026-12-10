// LEGACY (deliberately flawed) - document creation is mixed into the upload workflow.
//
// Problem: prepareUpload() validates, counts pages and renders a preview, and it also decides
// which concrete class to construct. Each new format forces an edit to this stable workflow.
// Format::Image already exists, but nobody edited the if/else chain, so images are rejected.
// Fixed by the Factory Method pattern (refactored/documents.h).
#pragma once

#include <memory>
#include <string>

namespace legacy {

enum class Format { Pdf, Text, Image };

struct Upload {
    std::string name;
    Format format;
    std::string bytes;
};

struct PreparedDocument {
    int pages;
    std::string preview;
};

class Document {
public:
    virtual ~Document() = default;
    virtual void validate() const = 0;
    virtual int pageCount() const = 0;
    virtual std::string renderPreview() const = 0;
};

class PdfDocument : public Document {
public:
    explicit PdfDocument(const Upload& upload) : bytes(upload.bytes) {}
    void validate() const override;
    int pageCount() const override;
    std::string renderPreview() const override;

private:
    std::string bytes;
};

class TextDocument : public Document {
public:
    explicit TextDocument(const Upload& upload) : bytes(upload.bytes) {}
    void validate() const override;
    int pageCount() const override;
    std::string renderPreview() const override;

private:
    std::string bytes;
};

PreparedDocument prepareUpload(const Upload& upload);

}  // namespace legacy
