#include "pdfium_provider_internal.hpp"

namespace cgpui::pdf::pdfium {
namespace {

int pause_if_cancelled(Pause* pause) {
  return static_cast<const std::stop_token*>(pause->user)->stop_requested();
}

} // namespace

PdfResult<DecodedImageBitmap> Provider::render(
    std::uint32_t page, std::uint32_t width, std::uint32_t height,
    int rotation, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (rotation < 0 || rotation > 270 || rotation % 90 != 0)
    return std::unexpected(PdfError::unsupported);
  if (!width || !height || width > 8192 || height > 8192 || width * height > 16 * 1024 * 1024)
    return std::unexpected(PdfError::limit);
  std::lock_guard lock(gate());
  auto source = load_locked(page, stop);
  if (!source) return std::unexpected(source.error());
  // Render on opaque white. Reverse byte order lets PDFium write RGBA
  // directly into our owned, tightly packed output with no second image.
  DecodedImageBitmap result;
  result.width = width;
  result.height = height;
  result.stride = width * 4;
  result.format = ImageFormat::rgba8_unorm;
  result.pixels.assign(result.stride * height, 255);
  constexpr int bgra = 4, reverse_bytes = 0x10, limited_image_cache = 0x200;
  const int w = static_cast<int>(width), h = static_cast<int>(height);
  std::unique_ptr<BitmapTag, void (*)(Bitmap)> bitmap(
      library_->FPDFBitmap_CreateEx(w, h, bgra, result.pixels.data(), w * 4),
      library_->FPDFBitmap_Destroy);
  if (!bitmap) return std::unexpected(PdfError::render_failed);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  Pause pause{1, pause_if_cancelled, &stop};
  int status = library_->FPDF_RenderPageBitmap_Start(
      bitmap.get(), source->get(), 0, 0, w, h, rotation / 90,
      reverse_bytes | limited_image_cache, &pause);
  // Close progressive rendering on every path, before its bitmap or page.
  std::unique_ptr<PageTag, void (*)(Page)> session(source->get(), library_->FPDF_RenderPage_Close);
  constexpr int pending = 1, done = 2;
  while (status == pending && !stop.stop_requested())
    status = library_->FPDF_RenderPage_Continue(session.get(), &pause);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (status != done) return std::unexpected(PdfError::render_failed);
  return result;
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

} // namespace cgpui::pdf::pdfium
