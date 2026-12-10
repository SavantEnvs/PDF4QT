// PDF file -> `PdfTool optimize` (pdftooloptimize.cpp): PDFOptimizer with every pass (dereference, remove
// null/unused objects, merge identical objects, shrink storage, recompress Flate streams), then
// PDFDocumentWriter serialization to memory and a strict re-read of the written file.
#include <QBuffer>
#include "fuzz_common.h"
#include "pdfdocumentreader.h"
#include "pdfdocumentwriter.h"
#include "pdfexception.h"
#include "pdfoptimizer.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        pdf::PDFOptimizer optimizer(pdf::PDFOptimizer::All, nullptr);
        optimizer.setDocument(&document);
        optimizer.optimize();
        pdf::PDFDocument optimized = optimizer.takeOptimizedDocument();

        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        pdf::PDFDocumentWriter writer(nullptr);
        if (!writer.write(&buffer, &optimized))
            return 0;
        pdf::PDFDocumentReader reader(nullptr, [](bool* ok) { *ok = false; return QString(); }, false, false);
        pdf::PDFDocument reread = reader.readFromBuffer(buffer.data());
        (void)reread;
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
