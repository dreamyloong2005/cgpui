#pragma once

#include "pdfium_provider_internal.hpp"

#include <string_view>

namespace cgpui::pdf::pdfium {

using TextOwner = std::unique_ptr<TextPageTag, void (*)(TextPage)>;

// Valid only during the callback. [first,next) is in PDFium character
// indices, not UTF-8 bytes. A surrogate pair maps to a single scalar.
struct TextScalar {
  TextPage layer;
  int first, next;
  unsigned code;
  std::string_view bytes;
};

std::string_view encode_utf8(char (&bytes)[4], unsigned code);

// All consumers see exactly the same UTF-8 bytes and PDFium index spans.
// A bounds request can stop at its end without allocating the page string.
template<class Emit>
PdfResult<TextOwner> read_text(const Library& api, Document doc, Page page,
                               std::stop_token stop, Emit emit) {
  constexpr unsigned long copy_permission = 0x10;
  if (!(api.FPDF_GetDocPermissions(doc) & copy_permission))
    return std::unexpected(PdfError::unsupported);
  TextOwner layer(api.FPDFText_LoadPage(page), api.FPDFText_ClosePage);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!layer) return std::unexpected(PdfError::corrupt);
  const int count = api.FPDFText_CountChars(layer.get());
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (count < 0) return std::unexpected(PdfError::corrupt);
  if (count > 1'000'000) return std::unexpected(PdfError::limit);
  for (int i = 0; i < count;) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    const int first = i;
    auto code = api.FPDFText_GetUnicode(layer.get(), i++);
    if (!code) continue;
    if (code >= 0xd800 && code <= 0xdbff && i < count) {
      const auto next = api.FPDFText_GetUnicode(layer.get(), i);
      if (next >= 0xdc00 && next <= 0xdfff) {
        code = 0x10000 + ((code - 0xd800) << 10) + next - 0xdc00;
        ++i;
      }
    }
    if (code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) code = 0xfffd;
    char bytes[4];
    if (!emit(TextScalar{layer.get(), first, i, code, encode_utf8(bytes, code)})) break;
  }
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  return layer;
}

} // namespace cgpui::pdf::pdfium
