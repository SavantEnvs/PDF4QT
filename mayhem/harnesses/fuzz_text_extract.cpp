// PDF file -> text extraction as `PdfTool fetch-text` does it (pdftoolfetchtext.cpp): PDFDocumentTextFlowFactory
// with the automatic algorithm (structure tree when tagged, else docstrum layout) and the content-stream
// algorithm, over the first four pages: text layout generator, fonts/ToUnicode CMaps, encodings, structure tree.
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfdocumenttextflow.h"
#include "pdfexception.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        std::vector<pdf::PDFInteger> pages;
        for (size_t i = 0; i < document.getCatalog()->getPageCount() && i < 4; ++i)
            pages.push_back(static_cast<pdf::PDFInteger>(i));
        for (auto algorithm : { pdf::PDFDocumentTextFlowFactory::Algorithm::Auto,
                                pdf::PDFDocumentTextFlowFactory::Algorithm::Content })
        {
            pdf::PDFDocumentTextFlowFactory factory;
            factory.setCalculateBoundingBoxes(true);
            pdf::PDFDocumentTextFlow flow = factory.create(&document, pages, algorithm);
            volatile qsizetype sink = flow.getText().size();
            (void)sink;
        }
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
