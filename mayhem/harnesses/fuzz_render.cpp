// PDF file -> page rasterization as `PdfTool render` does it (pdftoolrender.cpp): content-stream processor,
// fonts (FreeType, CMaps, Type3), color spaces + CMS, shadings/patterns, functions, images (JPEG, JPX,
// JBIG2, CCITT), annotation appearances, QPainter backend. First two pages, capped at 200x200 pixels.
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfcms.h"
#include "pdfconstants.h"
#include "pdfcolorspaces.h"
#include "pdfexception.h"
#include "pdffont.h"
#include "pdfoptionalcontent.h"
#include "pdfpage.h"
#include "pdfpattern.h"
#include "pdfrenderer.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        const size_t pageCount = document.getCatalog()->getPageCount();
        if (pageCount == 0)
            return 0;

        pdf::PDFOptionalContentActivity optionalContentActivity(&document, pdf::OCUsage::Export, nullptr);
        pdf::PDFCMSManager cmsManager(nullptr);
        pdf::PDFMeshQualitySettings meshQualitySettings;
        pdf::PDFFontCache fontCache(pdf::DEFAULT_FONT_CACHE_LIMIT, pdf::DEFAULT_REALIZED_FONT_CACHE_LIMIT);
        pdf::PDFICCProfileCache iccProfileCache;
        pdf::PDFModifiedDocument md(&document, &optionalContentActivity);
        fontCache.setDocument(md);

        pdf::PDFRenderer::Features features = pdf::PDFRenderer::Antialiasing | pdf::PDFRenderer::TextAntialiasing |
                                               pdf::PDFRenderer::DisplayAnnotations | pdf::PDFRenderer::ClipToCropBox;
        pdf::PDFRasterizerPool pool(&document, &fontCache, &iccProfileCache, &cmsManager, &optionalContentActivity,
                                    features, meshQualitySettings, 1, pdf::RendererEngine::QPainter, nullptr);
        std::vector<pdf::PDFInteger> pages;
        for (size_t i = 0; i < pageCount && i < 2; ++i)
            pages.push_back(static_cast<pdf::PDFInteger>(i));
        auto sizeGetter = [](const pdf::PDFPage* page) -> QSize
        {
            QSizeF s = page->getRotatedMediaBox().size();
            if (!(s.width() > 0 && s.height() > 0))
                return QSize(1, 1);
            return s.scaled(200, 200, Qt::KeepAspectRatio).toSize().expandedTo(QSize(1, 1));
        };
        volatile int sink = 0;
        pool.render(pages, sizeGetter, [&sink](pdf::PDFRenderedPageImage& img) { sink += img.pageImage.width(); }, nullptr);
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
