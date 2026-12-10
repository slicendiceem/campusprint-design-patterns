// FACTORY METHOD PATTERN
//   Product:           Document
//   Concrete products: PdfDocument, TextDocument, ImageDocument (change-request extension)
//   Creator:           DocumentWorkflow (prepare() is written once and never changes)
//   Factory method:    createDocument()
//   Concrete creators: PdfWorkflow, TextWorkflow, ImageWorkflow (change-request extension)
//
// WorkflowRegistry is the small routing table that picks a creator by file extension.
//
// SIMULATION NOTICE: page counting and previews are simplified fixtures for coursework.
// They are not production PDF/image parsers.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace campusprint {

struct Upload {
    std::string fileName;
    std::string bytes;
};

struct PreparedDocument {
    int pages;
    std::string preview;
    std::string format;    // "PDF", "Text", "Image"
    std::string product;   // concrete product class, for the pattern trace
};

class Document {
public:
    virtual ~Document() = default;
    virtual void validate() const = 0;  // throws std::invalid_argument
    virtual int pageCount() const = 0;
    virtual std::string renderPreview() const = 0;
    virtual std::string typeName() const = 0;
};

class PdfDocument : public Document {
    std::string bytes;

public:
    explicit PdfDocument(const Upload& upload) : bytes(upload.bytes) {}
    void validate() const override;
    int pageCount() const override;  // counts "/Type /Page" objects, not "/Type /Pages"
    std::string renderPreview() const override;
    std::string typeName() const override { return "PdfDocument"; }
};

class TextDocument : public Document {
    std::string bytes;

public:
    static constexpr int kColumns = 80;
    static constexpr int kLinesPerPage = 50;

    explicit TextDocument(const Upload& upload) : bytes(upload.bytes) {}
    void validate() const override;
    int pageCount() const override;  // wrapped lines / 50, rounded up
    std::string renderPreview() const override;
    std::string typeName() const override { return "TextDocument"; }
};

class ImageDocument : public Document {
    std::string bytes;

public:
    explicit ImageDocument(const Upload& upload) : bytes(upload.bytes) {}
    void validate() const override;  // PNG or JPEG signature
    int pageCount() const override { return 1; }
    std::string renderPreview() const override;
    std::string typeName() const override { return "ImageDocument"; }
};

class DocumentWorkflow {
protected:
    virtual std::unique_ptr<Document> createDocument(const Upload& upload) const = 0;

public:
    virtual ~DocumentWorkflow() = default;
    virtual std::string name() const = 0;
    virtual std::string formatName() const = 0;

    PreparedDocument prepare(const Upload& upload) const {
        auto document = createDocument(upload);
        document->validate();
        return {document->pageCount(), document->renderPreview(), formatName(), document->typeName()};
    }
};

class PdfWorkflow : public DocumentWorkflow {
protected:
    std::unique_ptr<Document> createDocument(const Upload& upload) const override {
        return std::make_unique<PdfDocument>(upload);
    }

public:
    std::string name() const override { return "PdfWorkflow"; }
    std::string formatName() const override { return "PDF"; }
};

class TextWorkflow : public DocumentWorkflow {
protected:
    std::unique_ptr<Document> createDocument(const Upload& upload) const override {
        return std::make_unique<TextDocument>(upload);
    }

public:
    std::string name() const override { return "TextWorkflow"; }
    std::string formatName() const override { return "Text"; }
};

class ImageWorkflow : public DocumentWorkflow {
protected:
    std::unique_ptr<Document> createDocument(const Upload& upload) const override {
        return std::make_unique<ImageDocument>(upload);
    }

public:
    std::string name() const override { return "ImageWorkflow"; }
    std::string formatName() const override { return "Image"; }
};

// Lower-case extension without the dot, or "" when the name has none.
std::string extensionOf(const std::string& fileName);

class WorkflowRegistry {
public:
    static WorkflowRegistry withDefaultWorkflows();  // .pdf, .txt, .png/.jpg/.jpeg

    void add(const std::vector<std::string>& extensions, std::shared_ptr<DocumentWorkflow> workflow);
    const DocumentWorkflow& select(const std::string& fileName) const;  // throws std::invalid_argument
    std::vector<std::string> extensions() const;

private:
    std::map<std::string, std::shared_ptr<DocumentWorkflow>> byExtension_;
};

}  // namespace campusprint
