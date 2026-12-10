// Shared setup for the PDF4QT libFuzzer harnesses.
#pragma once
#include <cstddef>
#include <cstdint>
#include "pdfdocument.h"

namespace fuzz {
// Reads the input as a whole PDF file the way PdfTool does (permissive reading, empty user password).
// Returns false if the reader rejected it.
bool readDocument(const uint8_t* data, size_t size, pdf::PDFDocument& document);
}
