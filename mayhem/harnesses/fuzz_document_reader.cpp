// PDF file -> PDFDocumentReader (lexer, parser, xref tables/streams, object streams, stream filters,
// security handler, damaged-file recovery) -> catalog walk (page tree, page boxes, resources, contents).
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfpage.h"
#include "pdfexception.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        const pdf::PDFCatalog* catalog = document.getCatalog();
        const size_t pageCount = catalog->getPageCount();
        for (size_t i = 0; i < pageCount && i < 64; ++i)
        {
            const pdf::PDFPage* page = catalog->getPage(i);
            if (!page)
                continue;
            (void)page->getRotatedMediaBox();
            (void)page->getCropBox();
            (void)page->getResources();
            (void)page->getContents();
            for (const pdf::PDFObjectReference& ref : page->getAnnotations())
                (void)document.getObjectByReference(ref);
        }
        (void)document.getInfo();
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
