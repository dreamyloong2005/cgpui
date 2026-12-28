#include "pdfium_provider_internal.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <utility>

namespace cgpui::pdf::pdfium {
namespace {

PdfError document_error(unsigned long code) {
  switch (code) {
    case 2: return PdfError::io;
    case 4: return PdfError::password;
    case 5: return PdfError::unsupported; // Unknown encryption/security scheme.
    default: return PdfError::corrupt;
  }
}

} // namespace

Provider::Provider(std::shared_ptr<Library> library) : library_(std::move(library)) {}

Provider::~Provider() {
  std::lock_guard lock(gate());
  if (document_) library_->FPDF_CloseDocument(document_);
  // Release the last strong reference before unlocking. A factory must not
  // initialize another library while this one is still shutting down.
  library_.reset();
}

PdfResult<void> Provider::open(const std::filesystem::path& path, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  std::error_code ec;
  if (path.native().find(std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos ||
      !std::filesystem::is_regular_file(path, ec)) return std::unexpected(PdfError::io);
  const auto length = std::filesystem::file_size(path, ec);
  if (ec) return std::unexpected(PdfError::io);
  if (!length) return std::unexpected(PdfError::corrupt);
  if (length > 256 * 1024 * 1024) return std::unexpected(PdfError::limit);
  std::ifstream input(path, std::ios::binary);
  if (!input) return std::unexpected(PdfError::io);
  const auto size = static_cast<std::size_t>(length);
  auto bytes = std::make_unique_for_overwrite<char[]>(size);
  for (std::size_t at = 0; at < size;) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    const auto chunk = std::min<std::size_t>(size - at, 64 * 1024);
    if (!input.read(bytes.get() + at, static_cast<std::streamsize>(chunk)))
      return std::unexpected(PdfError::io);
    at += chunk;
  }

  std::lock_guard lock(gate());
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  std::unique_ptr<DocumentTag, void (*)(Document)> next(
      library_->FPDF_LoadMemDocument64(bytes.get(), size, nullptr), library_->FPDF_CloseDocument);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!next) return std::unexpected(document_error(library_->FPDF_GetLastError()));
  const int pages = library_->FPDF_GetPageCount(next.get());
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (pages <= 0) return std::unexpected(PdfError::corrupt);
  if (pages > 100'000) return std::unexpected(PdfError::limit);
  if (document_) library_->FPDF_CloseDocument(document_);
  bytes_ = std::move(bytes);
  document_ = next.release();
  count_ = static_cast<std::uint32_t>(pages);
  return {};
} catch (const std::bad_alloc&) {
  return std::unexpected(PdfError::limit);
}

std::uint32_t Provider::page_count() const { return count_; }

PdfResult<Size> Provider::page_size(std::uint32_t page, std::stop_token stop) {
  std::lock_guard lock(gate());
  return size_locked(page, stop);
}

PdfResult<Size> Provider::size_locked(std::uint32_t page, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (page >= count_) return std::unexpected(PdfError::invalid_page);
  PageSize size{};
  const auto ok = library_->FPDF_GetPageSizeByIndexF(document_, static_cast<int>(page), &size);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!ok || !std::isfinite(size.width) || !std::isfinite(size.height) ||
      size.width <= 0 || size.height <= 0) return std::unexpected(PdfError::corrupt);
  if (size.width > 200'000 || size.height > 200'000) return std::unexpected(PdfError::limit);
  return Size{size.width, size.height};
}

PdfResult<Provider::PageOwner> Provider::load_locked(std::uint32_t page, std::stop_token stop) {
  auto size = size_locked(page, stop);
  if (!size) return std::unexpected(size.error());
  PageOwner handle(library_->FPDF_LoadPage(document_, static_cast<int>(page)), library_->FPDF_ClosePage);
  if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!handle) return std::unexpected(PdfError::corrupt);
  return handle;
}

} // namespace cgpui::pdf::pdfium
