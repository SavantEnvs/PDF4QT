// Process-wide setup kept across inputs on purpose: one QGuiApplication (Qt needs exactly one, and fonts /
// QImage rendering need a Gui application) on the offscreen platform, and the library's execution policy
// pinned to single-threaded so each input runs deterministically on the fuzzer thread. Neither is changed
// by any input.
#include "fuzz_common.h"
#include "pdfdocumentreader.h"
#include "pdfexecutionpolicy.h"
#include <QGuiApplication>
#include <QByteArray>
#include <QString>

static QGuiApplication* g_app = nullptr;

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    static int qargc = 1;
    static char name[] = "pdf4qt_fuzz";
    static char* qargv[] = { name, nullptr };
    g_app = new QGuiApplication(qargc, qargv);
    pdf::PDFExecutionPolicy::setStrategy(pdf::PDFExecutionPolicy::Strategy::SingleThreaded);
    (void)argc; (void)argv;
    return 0;
}

namespace fuzz {
bool readDocument(const uint8_t* data, size_t size, pdf::PDFDocument& document)
{
    pdf::PDFDocumentReader reader(nullptr, [](bool* ok) { *ok = true; return QString(); }, true, false);
    document = reader.readFromBuffer(QByteArray(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size)));
    return reader.getReadingResult() == pdf::PDFDocumentReader::Result::OK;
}
}
