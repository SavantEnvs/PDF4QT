// PDF file -> the document walks of `PdfTool info-struct-tree` and `info-javascript`: structure tree
// (PDFStructureTree::parse, attributes, marked content refs), JavaScript scan of document/named/form/page/
// annotation actions, plus outline, named destinations and embedded files from the catalog.
#include <functional>
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfexception.h"
#include "pdfjavascriptscanner.h"
#include "pdfoutline.h"
#include "pdfstructuretree.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        const pdf::PDFCatalog* catalog = document.getCatalog();
        pdf::PDFStructureTree tree = pdf::PDFStructureTree::parse(&document.getStorage(), catalog->getStructureTreeRoot());
        volatile size_t sink = tree.getChildCount();

        std::vector<pdf::PDFInteger> pages;
        for (size_t i = 0; i < catalog->getPageCount() && i < 64; ++i)
            pages.push_back(static_cast<pdf::PDFInteger>(i));
        pdf::PDFJavaScriptScanner scanner(&document);
        auto entries = scanner.scan(pages, pdf::PDFJavaScriptScanner::ScanMask | pdf::PDFJavaScriptScanner::Optimize);
        sink += entries.size();

        size_t visited = 0;
        std::function<void(const pdf::PDFOutlineItem*)> walk = [&](const pdf::PDFOutlineItem* item)
        {
            if (!item || ++visited > 10000)
                return;
            sink += item->getTitle().size();
            for (size_t i = 0; i < item->getChildCount(); ++i)
                walk(item->getChild(i));
        };
        walk(catalog->getOutlineRootPtr().data());
        sink += catalog->getNamedDestinations().size() + catalog->getEmbeddedFiles().size();
        (void)sink;
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
