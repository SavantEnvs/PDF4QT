// PDF file -> forms as the viewer shows them: PDFFormManager::setDocument parses the AcroForm (PDFForm::parse,
// field tree, widgets) and, for an /XFA form, the XFA engine (pdfxfaengine.cpp: XDP/XML template parsing,
// layout, paging); then drawXFAForm paints page 0 into a 200x200 QImage.
#include <QImage>
#include <QPainter>
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfexception.h"
#include "pdfform.h"
#include "pdfoptionalcontent.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        pdf::PDFOptionalContentActivity optionalContentActivity(&document, pdf::OCUsage::View, nullptr);
        pdf::PDFFormManager formManager(nullptr);
        formManager.setDocument(pdf::PDFModifiedDocument(&document, &optionalContentActivity));
        if (formManager.hasXFAForm() && document.getCatalog()->getPageCount() > 0)
        {
            const pdf::PDFPage* page = document.getCatalog()->getPage(0);
            QImage image(200, 200, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::white);
            QPainter painter(&image);
            QList<pdf::PDFRenderError> errors;
            QRectF box = page->getRotatedMediaBox();
            QTransform matrix;
            if (box.width() > 0 && box.height() > 0)
                matrix.scale(200.0 / box.width(), 200.0 / box.height());
            formManager.drawXFAForm(matrix, page, errors, &painter);
        }
        formManager.setDocument(pdf::PDFModifiedDocument());
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
