// PDF file -> `PdfTool ink-coverage` (pdftoolinkcoverage.cpp): PDFInkMapper spot colors and
// PDFInkCoverageCalculator, i.e. the transparency renderer (blend modes, soft masks, transparency groups,
// spot/DeviceN inks) over the first page at 200x200.
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfcms.h"
#include "pdfconstants.h"
#include "pdfcolorspaces.h"
#include "pdfexception.h"
#include "pdffont.h"
#include "pdfoptionalcontent.h"
#include "pdftransparencyrenderer.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        if (document.getCatalog()->getPageCount() == 0)
            return 0;
        pdf::PDFOptionalContentActivity optionalContentActivity(&document, pdf::OCUsage::Print, nullptr);
        pdf::PDFCMSManager cmsManager(nullptr);
        pdf::PDFFontCache fontCache(pdf::DEFAULT_FONT_CACHE_LIMIT, pdf::DEFAULT_REALIZED_FONT_CACHE_LIMIT);
        pdf::PDFICCProfileCache iccProfileCache;
        pdf::PDFModifiedDocument md(&document, &optionalContentActivity);
        fontCache.setDocument(md);
        iccProfileCache.setDocument(md);
        pdf::PDFInkMapper inkMapper(&cmsManager, &document);
        inkMapper.createSpotColors(true);
        pdf::PDFInkCoverageCalculator calculator(&document, &fontCache, &iccProfileCache, &cmsManager,
                                                 &optionalContentActivity, &inkMapper, nullptr,
                                                 pdf::PDFTransparencyRendererSettings());
        calculator.perform(QSize(200, 200), { 0 });
        volatile bool sink = calculator.getInkCoverage(0) != nullptr;
        (void)sink;
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
