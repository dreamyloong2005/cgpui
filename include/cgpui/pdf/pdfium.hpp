#pragma once

#include "cgpui/pdf/provider.hpp"

#include <memory>

namespace cgpui::pdf {

// Supply a trusted, absolute path to a compatible 64-bit PDFium library.
// No PATH lookup or automatic installation. Providers share the same
// library until the last one is destroyed; do not initialize PDFium outside
// this adapter in the same process. The adapter never invokes form actions.
[[nodiscard]] PdfResult<std::unique_ptr<PdfDocumentProvider>> make_pdfium_provider(
    const std::filesystem::path& library);

} // namespace cgpui::pdf
