#pragma once

#include "../../src/pdf/pdfium_provider_internal.hpp"

#include <chrono>
#include <fstream>

// Exercise the real provider's index conversion and optional ABI even on
// hosts without a PDFium install. The opaque handles stay in this process.
namespace cgpui::pdf::pdfium {
struct DocumentTag {};
struct PageTag {};
struct TextPageTag {};
} // namespace cgpui::pdf::pdfium

namespace cgpui::pdf::pdfium::stub {

namespace fs = std::filesystem;

struct TempFile {
  fs::path path;
  ~TempFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};

inline DocumentTag document;
inline PageTag page;
inline TextPageTag text;
inline int layers = 0;

inline bool open_document(PdfDocumentProvider& doc, const char* prefix) {
  const auto id = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  const auto path = fs::temp_directory_path() / (prefix + id);
  std::ofstream file(path, std::ios::binary | std::ios::noreplace);
  if (!file) return false;
  const TempFile owned{path};
  file << "stub";
  file.close();
  return file && doc.open(path);
}

inline auto fake_library() {
  auto api = std::make_shared<Library>();
  api->FPDF_LoadMemDocument64 = [](const void*, std::size_t, const char*) { return &document; };
  api->FPDF_GetPageCount = [](Document) { return 1; };
  api->FPDF_CloseDocument = [](Document) {};
  api->FPDF_GetPageSizeByIndexF = [](Document, int, PageSize* size) {
    *size = {8, 8};
    return 1;
  };
  api->FPDF_LoadPage = [](Document, int) { return &page; };
  api->FPDF_ClosePage = [](Page) {};
  api->FPDF_GetDocPermissions = [](Document) { return 0x10UL; };
  api->FPDFText_LoadPage = [](Page) { ++layers; return &text; };
  api->FPDFText_ClosePage = [](TextPage) { --layers; };
  api->FPDF_PageToDevice = [](Page, int, int, int w, int h, int rot, double x, double y, int* u, int* v) {
    // Simulate a page's built-in clockwise rotation. No additional user rotation.
    if (rot) return 0;
    *u = static_cast<int>(y * w / 8);
    *v = static_cast<int>(x * h / 8);
    return 1;
  };
  return api;
}

} // namespace cgpui::pdf::pdfium::stub
