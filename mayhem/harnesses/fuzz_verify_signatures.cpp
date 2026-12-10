// PDF file -> signature verification as `PdfTool verify-signatures` does it (pdftoolverifysignatures.cpp):
// AcroForm parsing (PDFForm::parse), signature fields, byte ranges, PKCS#7/CMS + RFC 3161 timestamp parsing
// and certificate chains via OpenSSL, the document security store. Empty certificate store, no system store
// (fixed, input-independent trust state).
#include <QByteArray>
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfcertificatestore.h"
#include "pdfexception.h"
#include "pdfform.h"
#include "pdfsignaturehandler.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        pdf::PDFCertificateStore certificateStore;
        pdf::PDFSignatureHandler::Parameters parameters;
        parameters.store = &certificateStore;
        parameters.dss = &document.getCatalog()->getDocumentSecurityStore();
        parameters.enableVerification = true;
        parameters.ignoreExpirationDate = true;
        parameters.useSystemCertificateStore = false;
        pdf::PDFForm form = pdf::PDFForm::parse(&document, document.getCatalog()->getFormObject());
        // readFromBuffer keeps the buffer as the document source (PDFDocumentReader::getSource()).
        QByteArray source(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size));
        auto results = pdf::PDFSignatureHandler::verifySignatures(form, source, parameters);
        volatile size_t sink = results.size();
        (void)sink;
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
