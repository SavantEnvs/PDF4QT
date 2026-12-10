// PDF file -> page assembly as `PdfTool unite` does it (pdftoolunite.cpp), with the input united with itself:
// PDFDocumentBuilder flattenPageTree / copyFrom / appendTo / mergeNames (the code upstream fixed for
// issue #190, b6fda40128), createDocumentParts, PDFOptimizer, then PDFDocumentWriter to memory.
#include <QBuffer>
#include "fuzz_common.h"
#include "pdfcatalog.h"
#include "pdfdocumentbuilder.h"
#include "pdfdocumentwriter.h"
#include "pdfexception.h"
#include "pdfoptimizer.h"
#include "pdfsecurityhandler.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    try
    {
        pdf::PDFDocument document;
        if (!fuzz::readDocument(data, size, document))
            return 0;
        if (!document.getStorage().getSecurityHandler()->isAllowed(pdf::PDFSecurityHandler::Permission::Assemble))
            return 0;

        pdf::PDFDocumentBuilder documentBuilder;
        documentBuilder.createDocument();
        std::vector<size_t> documentPartPageCounts;
        pdf::PDFObjectReference ocPropertiesMerged = documentBuilder.addObject(pdf::PDFObject());
        pdf::PDFObjectReference formMerged = documentBuilder.addObject(pdf::PDFObject());
        pdf::PDFObjectReference namesMerged = documentBuilder.addObject(pdf::PDFObject());
        std::vector<pdf::PDFObjectReference> pages;

        for (int copy = 0; copy < 2; ++copy)
        {
            pdf::PDFDocumentBuilder temporaryBuilder(&document);
            temporaryBuilder.flattenPageTree();
            std::vector<pdf::PDFObjectReference> objectsToMerge = temporaryBuilder.getPages();

            pdf::PDFObjectReference acroFormReference;
            pdf::PDFObjectReference namesReference;
            pdf::PDFObjectReference ocPropertiesReference;
            pdf::PDFObject formObject = document.getCatalog()->getFormObject();
            if (formObject.isReference())
                acroFormReference = formObject.getReference();
            else
                acroFormReference = temporaryBuilder.addObject(formObject);
            if (const pdf::PDFDictionary* catalogDictionary = temporaryBuilder.getDictionaryFromObject(temporaryBuilder.getObjectByReference(temporaryBuilder.getCatalogReference())))
            {
                pdf::PDFObject namesObject = catalogDictionary->get("Names");
                if (namesObject.isReference())
                    namesReference = namesObject.getReference();
                pdf::PDFObject ocPropertiesObject = catalogDictionary->get("OCProperties");
                if (ocPropertiesObject.isReference())
                    ocPropertiesReference = ocPropertiesObject.getReference();
            }
            if (!namesReference.isValid())
                namesReference = temporaryBuilder.addObject(pdf::PDFObject());
            if (!ocPropertiesReference.isValid())
                ocPropertiesReference = temporaryBuilder.addObject(pdf::PDFObject());
            objectsToMerge.insert(objectsToMerge.end(), { acroFormReference, namesReference, ocPropertiesReference });

            std::vector<pdf::PDFObjectReference> references = pdf::PDFDocumentBuilder::createReferencesFromObjects(
                documentBuilder.copyFrom(pdf::PDFDocumentBuilder::createObjectsFromReferences(objectsToMerge), *temporaryBuilder.getStorage(), true));
            ocPropertiesReference = references.back(); references.pop_back();
            namesReference = references.back(); references.pop_back();
            acroFormReference = references.back(); references.pop_back();
            documentPartPageCounts.push_back(references.size());
            documentBuilder.appendTo(ocPropertiesMerged, documentBuilder.getObjectByReference(ocPropertiesReference));
            documentBuilder.appendTo(formMerged, documentBuilder.getObjectByReference(acroFormReference));
            documentBuilder.mergeNames(namesMerged, namesReference);
            pages.insert(pages.end(), references.cbegin(), references.cend());
        }

        documentBuilder.setPages(pages);
        if (!documentBuilder.getObjectByReference(ocPropertiesMerged).isNull())
            documentBuilder.setCatalogOptionalContentProperties(ocPropertiesMerged);
        if (!documentBuilder.getObjectByReference(namesMerged).isNull())
            documentBuilder.setCatalogNames(namesMerged);
        if (!documentBuilder.getObjectByReference(formMerged).isNull())
            documentBuilder.setCatalogAcroForm(formMerged);
        documentBuilder.flattenPageTree();
        documentBuilder.createDocumentParts(documentPartPageCounts);
        pdf::PDFDocument mergedDocument = documentBuilder.build();

        pdf::PDFOptimizer optimizer(pdf::PDFOptimizer::RemoveUnusedObjects | pdf::PDFOptimizer::ShrinkObjectStorage |
                                    pdf::PDFOptimizer::DereferenceSimpleObjects | pdf::PDFOptimizer::MergeIdenticalObjects, nullptr);
        optimizer.setDocument(&mergedDocument);
        optimizer.optimize();
        mergedDocument = optimizer.takeOptimizedDocument();

        QBuffer buffer;
        buffer.open(QIODevice::WriteOnly);
        pdf::PDFDocumentWriter writer(nullptr);
        (void)writer.write(&buffer, &mergedDocument);
    }
    catch (const pdf::PDFException&)
    {
    }
    return 0;
}
