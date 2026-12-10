// Functional oracle for mayhem/test.sh: drives Pdf4QtLibCore's public API on a PDF and prints facts that
// test.sh compares against golden output - reading result, page count, page boxes, extracted text, the
// size of a rasterized page, and a unite/write/re-read round trip.
#include <QBuffer>
#include <QFile>
#include <QGuiApplication>
#include <cstdio>
#include "pdfcatalog.h"
#include "pdfcms.h"
#include "pdfconstants.h"
#include "pdfcolorspaces.h"
#include "pdfdocumentreader.h"
#include "pdfdocumenttextflow.h"
#include "pdfdocumentwriter.h"
#include "pdfexecutionpolicy.h"
#include "pdffont.h"
#include "pdfoptionalcontent.h"
#include "pdfpage.h"
#include "pdfpattern.h"
#include "pdfrenderer.h"

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    pdf::PDFExecutionPolicy::setStrategy(pdf::PDFExecutionPolicy::Strategy::SingleThreaded);
    if (argc != 2)
    {
        std::fprintf(stderr, "usage: %s file.pdf\n", argv[0]);
        return 2;
    }
    QFile f(QString::fromLocal8Bit(argv[1]));
    if (!f.open(QIODevice::ReadOnly))
        return 2;
    QByteArray bytes = f.readAll();

    pdf::PDFDocumentReader reader(nullptr, [](bool* ok) { *ok = true; return QString(); }, true, false);
    pdf::PDFDocument document = reader.readFromBuffer(bytes);
    if (reader.getReadingResult() != pdf::PDFDocumentReader::Result::OK)
    {
        std::printf("read=failed\n");
        return 1;
    }
    std::printf("read=ok\n");
    const pdf::PDFCatalog* catalog = document.getCatalog();
    std::printf("pages=%zu\n", catalog->getPageCount());
    for (size_t i = 0; i < catalog->getPageCount(); ++i)
    {
        QRectF box = catalog->getPage(i)->getRotatedMediaBox();
        std::printf("page%zu=%.0fx%.0f\n", i, box.width(), box.height());
    }

    pdf::PDFDocumentTextFlowFactory factory;
    pdf::PDFDocumentTextFlow flow = factory.create(&document, pdf::PDFDocumentTextFlowFactory::Algorithm::Layout);
    QString text = flow.getText().simplified();
    std::printf("text=%s\n", text.toUtf8().constData());

    pdf::PDFOptionalContentActivity oca(&document, pdf::OCUsage::Export, nullptr);
    pdf::PDFCMSManager cms(nullptr);
    pdf::PDFMeshQualitySettings mesh;
    pdf::PDFFontCache fontCache(pdf::DEFAULT_FONT_CACHE_LIMIT, pdf::DEFAULT_REALIZED_FONT_CACHE_LIMIT);
    pdf::PDFICCProfileCache icc;
    fontCache.setDocument(pdf::PDFModifiedDocument(&document, &oca));
    pdf::PDFRasterizerPool pool(&document, &fontCache, &icc, &cms, &oca, pdf::PDFRenderer::None, mesh, 1,
                                pdf::RendererEngine::QPainter, nullptr);
    pool.render({ 0 }, [](const pdf::PDFPage*) { return QSize(100, 50); },
                [](pdf::PDFRenderedPageImage& img)
                {
                    int dark = 0;
                    for (int y = 0; y < img.pageImage.height(); ++y)
                        for (int x = 0; x < img.pageImage.width(); ++x)
                            if (qGray(img.pageImage.pixel(x, y)) < 128)
                                ++dark;
                    std::printf("render=%dx%d dark=%s\n", img.pageImage.width(), img.pageImage.height(), dark > 0 ? "yes" : "no");
                }, nullptr);

    QBuffer out;
    out.open(QIODevice::WriteOnly);
    pdf::PDFDocumentWriter writer(nullptr);
    if (!writer.write(&out, &document))
    {
        std::printf("write=failed\n");
        return 1;
    }
    pdf::PDFDocumentReader reader2(nullptr, [](bool* ok) { *ok = true; return QString(); }, false, false);
    pdf::PDFDocument reread = reader2.readFromBuffer(out.data());
    std::printf("roundtrip=%s pages=%zu\n", reader2.getReadingResult() == pdf::PDFDocumentReader::Result::OK ? "ok" : "failed",
                reread.getCatalog()->getPageCount());
    return 0;
}
