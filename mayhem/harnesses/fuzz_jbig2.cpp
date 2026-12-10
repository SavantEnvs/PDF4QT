// Standalone .jb2 file -> PDFJBIG2Decoder::decodeFileStream, exactly as JBIG2_Viewer opens a file
// (JBIG2_Viewer/mainwindow.cpp): segment headers, generic/refinement/text/halftone regions, symbol and
// pattern dictionaries, arithmetic + Huffman decoding.
#include <QByteArray>
#include "pdfexception.h"
#include "pdfjbig2decoder.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    pdf::PDFRenderErrorReporterDummy reporter;
    try
    {
        pdf::PDFJBIG2Decoder decoder(QByteArray(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size)), QByteArray(), &reporter);
        pdf::PDFImageData image = decoder.decodeFileStream();
        volatile unsigned sink = image.getWidth();
        (void)sink;
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
