// CCITTFaxDecode stream data -> PDFCCITTFaxDecoder::decode (Group 3 1D/2D, Group 4). The first 4 bytes are
// the /DecodeParms a PDF stream dictionary would carry (K, Columns, Rows, flags) - the same values
// pdfimage.cpp reads from the dictionary - and the rest is the encoded stream.
#include <QByteArray>
#include "pdfccittfaxdecoder.h"
#include "pdfexception.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 4)
        return -1;
    pdf::PDFCCITTFaxDecoderParameters p;
    p.K = static_cast<int8_t>(data[0]);                    // <0: G4, 0: G3 1D, >0: G3 2D
    p.columns = 1 + ((data[1] | ((data[3] & 0x0F) << 8)) % 2048);
    p.rows = data[2] & 0x7F;                                // 0 = until end of block / data
    // pdfimage.cpp always passes a two-entry /Decode array ([0 1] when the image dictionary has none).
    p.decode = (data[2] & 0x80) ? std::vector<pdf::PDFReal>{ 1.0, 0.0 } : std::vector<pdf::PDFReal>{ 0.0, 1.0 };
    p.hasEndOfLine = data[3] & 0x10;
    p.hasEncodedByteAlign = data[3] & 0x20;
    p.hasEndOfBlock = data[3] & 0x40;
    p.hasBlackIsOne = data[3] & 0x80;
    QByteArray stream(reinterpret_cast<const char*>(data + 4), static_cast<qsizetype>(size - 4));
    try
    {
        pdf::PDFCCITTFaxDecoder decoder(&stream, p);
        pdf::PDFImageData image = decoder.decode();
        volatile unsigned sink = image.getHeight();
        (void)sink;
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
