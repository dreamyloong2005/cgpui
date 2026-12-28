#pragma once

#include <cstddef>
#include <filesystem>
#include <mutex>

namespace cgpui::pdf::pdfium {

// 64-bit C ABI subset of PDFium's fpdfview.h, fpdf_progressive.h,
// fpdf_text.h and fpdf_doc.h. No form, action execution or JS entry points.
using Document = struct DocumentTag*;
using Page = struct PageTag*;
using Bitmap = struct BitmapTag*;
using TextPage = struct TextPageTag*;
using Link = struct LinkTag*;
using Action = struct ActionTag*;
using Bookmark = struct BookmarkTag*;
using Dest = struct DestTag*;
struct PageSize { float width, height; };
struct Bounds { float left, top, right, bottom; };
struct Pause {
  int version;
  int (*requested)(Pause*);
  void* user;
};

struct Library {
  std::filesystem::path path;
  void* handle = nullptr;
  bool initialized = false;
  Library() = default;
  Library(const Library&) = delete;
  Library& operator=(const Library&) = delete;
  ~Library();
  bool initialize(const std::filesystem::path& location);

  void (*FPDF_InitLibrary)();
  void (*FPDF_DestroyLibrary)();
  Document (*FPDF_LoadMemDocument64)(const void*, std::size_t, const char*);
  void (*FPDF_CloseDocument)(Document);
  unsigned long (*FPDF_GetLastError)();
  int (*FPDF_GetPageCount)(Document);
  int (*FPDF_GetPageSizeByIndexF)(Document, int, PageSize*);
  Page (*FPDF_LoadPage)(Document, int);
  void (*FPDF_ClosePage)(Page);
  Bitmap (*FPDFBitmap_CreateEx)(int, int, int, void*, int);
  void (*FPDFBitmap_Destroy)(Bitmap);
  int (*FPDF_RenderPageBitmap_Start)(Bitmap, Page, int, int, int, int, int, int, Pause*);
  int (*FPDF_RenderPage_Continue)(Page, Pause*);
  void (*FPDF_RenderPage_Close)(Page);
  unsigned long (*FPDF_GetDocPermissions)(Document);
  TextPage (*FPDFText_LoadPage)(Page);
  void (*FPDFText_ClosePage)(TextPage);
  int (*FPDFText_CountChars)(TextPage);
  unsigned (*FPDFText_GetUnicode)(TextPage, int);
  // Optional text-selection API; basic extraction doesn't require it.
  int (*FPDFText_CountRects)(TextPage, int, int) = nullptr;
  int (*FPDFText_GetRect)(TextPage, int, double*, double*, double*, double*) = nullptr;
  // Unlike GetRect, GetCharBox writes left, right, bottom, top.
  int (*FPDFText_GetCharBox)(TextPage, int, double*, double*, double*, double*) = nullptr;
  int (*FPDFLink_Enumerate)(Page, int*, Link*);
  int (*FPDFLink_GetAnnotRect)(Link, Bounds*);
  Action (*FPDFLink_GetAction)(Link);
  unsigned long (*FPDFAction_GetType)(Action);
  unsigned long (*FPDFAction_GetURIPath)(Document, Action, void*, unsigned long);
  int (*FPDF_PageToDevice)(Page, int, int, int, int, int, double, double, int*, int*);
  // Optional document outline. Destinations are resolved only within this document.
  Bookmark (*FPDFBookmark_GetFirstChild)(Document, Bookmark) = nullptr;
  Bookmark (*FPDFBookmark_GetNextSibling)(Document, Bookmark) = nullptr;
  unsigned long (*FPDFBookmark_GetTitle)(Bookmark, void*, unsigned long) = nullptr;
  Dest (*FPDFBookmark_GetDest)(Document, Bookmark) = nullptr;
  Action (*FPDFBookmark_GetAction)(Bookmark) = nullptr;
  Dest (*FPDFAction_GetDest)(Document, Action) = nullptr;
  int (*FPDFDest_GetDestPageIndex)(Document, Dest) = nullptr;
};

// Every interaction with PDFium, including initialization and teardown,
// runs under this gate. File I/O and caller UI work do not hold it.
std::mutex& gate();

} // namespace cgpui::pdf::pdfium
