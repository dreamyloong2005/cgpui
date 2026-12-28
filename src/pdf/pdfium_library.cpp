#include "pdfium_provider_internal.hpp"

#include <bit>
#include <utility>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
#define CGPUI_PDFIUM_WINDOWS
#include <windows.h>
#elif (defined(__linux__) && defined(__x86_64__) && !defined(__ANDROID__)) || \
    (defined(__APPLE__) && TARGET_OS_OSX && defined(__LP64__))
#define CGPUI_PDFIUM_POSIX
#include <dlfcn.h>
#endif

namespace cgpui::pdf::pdfium {

std::mutex& gate() {
  static std::mutex mutex;
  return mutex;
}

Library::~Library() {
  if (initialized) FPDF_DestroyLibrary();
  if (!handle) return;
#if defined(CGPUI_PDFIUM_WINDOWS)
  FreeLibrary(static_cast<HMODULE>(handle));
#elif defined(CGPUI_PDFIUM_POSIX)
  dlclose(handle);
#endif
}

bool Library::initialize(const std::filesystem::path& location) {
  path = location;
#if defined(CGPUI_PDFIUM_WINDOWS)
  handle = LoadLibraryExW(path.c_str(), nullptr,
      LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
#elif defined(CGPUI_PDFIUM_POSIX)
  handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
  if (!handle) return false;
  const auto resolve = [this]<class Function>(Function& slot, const char* name) {
#if defined(CGPUI_PDFIUM_WINDOWS)
    slot = std::bit_cast<Function>(GetProcAddress(static_cast<HMODULE>(handle), name));
#elif defined(CGPUI_PDFIUM_POSIX)
    slot = std::bit_cast<Function>(dlsym(handle, name));
#else
    slot = nullptr;
#endif
    return slot != nullptr;
  };
#define CGPUI_REQUIRE_PDFIUM(name) if (!resolve(name, #name)) return false
  CGPUI_REQUIRE_PDFIUM(FPDF_InitLibrary);
  CGPUI_REQUIRE_PDFIUM(FPDF_DestroyLibrary);
  CGPUI_REQUIRE_PDFIUM(FPDF_LoadMemDocument64);
  CGPUI_REQUIRE_PDFIUM(FPDF_CloseDocument);
  CGPUI_REQUIRE_PDFIUM(FPDF_GetLastError);
  CGPUI_REQUIRE_PDFIUM(FPDF_GetPageCount);
  CGPUI_REQUIRE_PDFIUM(FPDF_GetPageSizeByIndexF);
  CGPUI_REQUIRE_PDFIUM(FPDF_LoadPage);
  CGPUI_REQUIRE_PDFIUM(FPDF_ClosePage);
  CGPUI_REQUIRE_PDFIUM(FPDFBitmap_CreateEx);
  CGPUI_REQUIRE_PDFIUM(FPDFBitmap_Destroy);
  CGPUI_REQUIRE_PDFIUM(FPDF_RenderPageBitmap_Start);
  CGPUI_REQUIRE_PDFIUM(FPDF_RenderPage_Continue);
  CGPUI_REQUIRE_PDFIUM(FPDF_RenderPage_Close);
  CGPUI_REQUIRE_PDFIUM(FPDF_GetDocPermissions);
  CGPUI_REQUIRE_PDFIUM(FPDFText_LoadPage);
  CGPUI_REQUIRE_PDFIUM(FPDFText_ClosePage);
  CGPUI_REQUIRE_PDFIUM(FPDFText_CountChars);
  CGPUI_REQUIRE_PDFIUM(FPDFText_GetUnicode);
  CGPUI_REQUIRE_PDFIUM(FPDFLink_Enumerate);
  CGPUI_REQUIRE_PDFIUM(FPDFLink_GetAnnotRect);
  CGPUI_REQUIRE_PDFIUM(FPDFLink_GetAction);
  CGPUI_REQUIRE_PDFIUM(FPDFAction_GetType);
  CGPUI_REQUIRE_PDFIUM(FPDFAction_GetURIPath);
  CGPUI_REQUIRE_PDFIUM(FPDF_PageToDevice);
#undef CGPUI_REQUIRE_PDFIUM
  resolve(FPDFText_CountRects, "FPDFText_CountRects");
  resolve(FPDFText_GetRect, "FPDFText_GetRect");
  resolve(FPDFText_GetCharBox, "FPDFText_GetCharBox");
  resolve(FPDFBookmark_GetFirstChild, "FPDFBookmark_GetFirstChild");
  resolve(FPDFBookmark_GetNextSibling, "FPDFBookmark_GetNextSibling");
  resolve(FPDFBookmark_GetTitle, "FPDFBookmark_GetTitle");
  resolve(FPDFBookmark_GetDest, "FPDFBookmark_GetDest");
  resolve(FPDFBookmark_GetAction, "FPDFBookmark_GetAction");
  resolve(FPDFAction_GetDest, "FPDFAction_GetDest");
  resolve(FPDFDest_GetDestPageIndex, "FPDFDest_GetDestPageIndex");
  FPDF_InitLibrary();
  initialized = true;
  return true;
}

} // namespace cgpui::pdf::pdfium

namespace cgpui::pdf {

PdfResult<std::unique_ptr<PdfDocumentProvider>> make_pdfium_provider(
    const std::filesystem::path& library) {
  constexpr auto missing = std::unexpected(PdfError::backend_unavailable);
  if (!library.is_absolute() ||
      library.native().find(std::filesystem::path::value_type{}) != std::filesystem::path::string_type::npos)
    return missing;
  std::error_code ec;
  const auto location = std::filesystem::canonical(library, ec);
  if (ec || !std::filesystem::is_regular_file(location, ec)) return missing;
  std::lock_guard lock(pdfium::gate());
  static std::weak_ptr<pdfium::Library> current;
  auto runtime = current.lock();
  if (runtime) {
    if (runtime->path != location) return missing;
  } else {
    runtime = std::make_shared<pdfium::Library>();
    if (!runtime->initialize(location)) return missing;
    current = runtime;
  }
  return std::make_unique<pdfium::Provider>(std::move(runtime));
}

} // namespace cgpui::pdf
