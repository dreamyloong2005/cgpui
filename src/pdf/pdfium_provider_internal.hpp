#pragma once

#include "cgpui/pdf/pdfium.hpp"
#include "pdfium_api_internal.hpp"

namespace cgpui::pdf::pdfium {

bool normalize_rect(const Library& api, Page page, double left, double top,
                    double right, double bottom, Rect& bounds);

class Provider final : public PdfDocumentProvider {
 public:
  explicit Provider(std::shared_ptr<Library> library);
  ~Provider() override;
  PdfResult<void> open(const std::filesystem::path&, std::stop_token) override;
  std::uint32_t page_count() const override;
  PdfResult<Size> page_size(std::uint32_t, std::stop_token) override;
  PdfResult<DecodedImageBitmap> render(
      std::uint32_t, std::uint32_t, std::uint32_t, int, std::stop_token) override;
  PdfResult<std::string> text(std::uint32_t, std::stop_token) override;
  PdfResult<PdfTextLayer> text_layer(std::uint32_t, std::stop_token) override;
  PdfResult<std::vector<Rect>> text_bounds(
      std::uint32_t, std::size_t, std::size_t, std::stop_token) override;
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token) override;
  PdfResult<std::vector<PdfBookmark>> outline(std::stop_token) override;

 private:
  using PageOwner = std::unique_ptr<PageTag, void (*)(Page)>;
  PdfResult<Size> size_locked(std::uint32_t page, std::stop_token stop);
  PdfResult<PageOwner> load_locked(std::uint32_t page, std::stop_token stop);

  std::shared_ptr<Library> library_;
  // LoadMemDocument64 borrows its buffer until CloseDocument.
  std::unique_ptr<char[]> bytes_;
  Document document_ = nullptr;
  std::uint32_t count_ = 0;
};

} // namespace cgpui::pdf::pdfium
