#include "pdfium_stub.hpp"

#include <cstring>
#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace cgpui::pdf::pdfium {
struct DestTag { int index; };
struct ActionTag { unsigned long type; Dest dest; };
struct BookmarkTag {
  std::u16string title = u"x";
  Bookmark child = nullptr, next = nullptr;
  Dest dest = nullptr;
  Action action = nullptr;
};
} // namespace cgpui::pdf::pdfium

namespace {
using namespace cgpui::pdf;
using namespace cgpui::pdf::pdfium;
using namespace cgpui::pdf::pdfium::stub;

Bookmark root = nullptr;
int action_calls = 0, title_calls = 0;
std::stop_source stop;

unsigned long title(Bookmark b, void* out, unsigned long size) {
  const auto bytes = static_cast<unsigned long>((b->title.size() + 1) * 2);
  if (out && size >= bytes) std::memcpy(out, b->title.c_str(), bytes);
  return bytes;
}

void install(Library& api) {
  api.FPDFBookmark_GetFirstChild = [](Document, Bookmark b) { return b ? b->child : root; };
  api.FPDFBookmark_GetNextSibling = [](Document, Bookmark b) { return b->next; };
  api.FPDFBookmark_GetTitle = title;
  api.FPDFBookmark_GetDest = [](Document, Bookmark b) { return b->dest; };
  api.FPDFBookmark_GetAction = [](Bookmark b) { return b->action; };
  api.FPDFAction_GetType = [](Action a) { return a->type; };
  api.FPDFAction_GetDest = [](Document, Action a) { ++action_calls; return a->dest; };
  api.FPDFDest_GetDestPageIndex = [](Document, Dest d) { return d->index; };
}
} // namespace

int main() {
  const auto unsupported = std::unexpected(PdfError::unsupported);
  const auto corrupt = std::unexpected(PdfError::corrupt);
  const auto limit = std::unexpected(PdfError::limit);
  const auto cancelled = std::unexpected(PdfError::cancelled);
  auto api = fake_library();
  Provider provider(api);
  PdfDocumentProvider& doc = provider;
  CHECK(doc.outline() == std::unexpected(PdfError::invalid_page));
  CHECK(open_document(doc, "cgpui-outline-") && doc.outline() == unsupported);
  install(*api);
  api->FPDFAction_GetDest = nullptr;
  CHECK(doc.outline() == unsupported && doc.page_size(0));
  install(*api);
  const auto empty = doc.outline();
  CHECK(empty && empty->empty());

  DestTag first{0}, past{1}, invalid{-1};
  ActionTag local{1, &first}, external{3, &first};
  BookmarkTag one{u"\r  A\n\t\u202e\U0001f680 \u2028B ", nullptr, nullptr, &first};
  BookmarkTag two{u"\t", nullptr, nullptr, nullptr, &local};
  BookmarkTag three{{0xd800, u'!', 0xdc00}, nullptr, nullptr, &past};
  BookmarkTag four{u"invalid", nullptr, nullptr, &invalid};
  BookmarkTag five{u"external", nullptr, nullptr, &first, &external};
  root = &one;
  one.child = &two;
  two.child = &three;
  two.next = &four;
  one.next = &five;
  for (const auto type : {0UL, 2UL, 3UL, 4UL, 5UL}) {
    external.type = type;
    action_calls = 0;
    const auto tree = doc.outline();
    CHECK(tree && tree->size() == 5 && action_calls == 1);
    const auto& rows = *tree;
    CHECK(rows[0].depth == 0 && rows[0].page == 0 && rows[0].title == "A \xf0\x9f\x9a\x80 B");
    CHECK(rows[1].depth == 1 && rows[1].page == 0 && rows[1].title == "Untitled");
    CHECK(rows[2].depth == 2 && !rows[2].page && rows[2].title == "\xef\xbf\xbd!\xef\xbf\xbd");
    CHECK(rows[3].depth == 1 && !rows[3].page && rows[3].title == "invalid");
    CHECK(rows[4].depth == 0 && !rows[4].page && rows[4].title == "external");
  }
  five.next = &one;
  CHECK(doc.outline() == corrupt);
  five.next = nullptr;
  three.child = &one;
  CHECK(doc.outline() == corrupt);

  std::vector<BookmarkTag> items(4097);
  root = items.data();
  for (unsigned i = 1; i < 32; ++i) items[i - 1].child = &items[i];
  const auto deep = doc.outline();
  CHECK(deep && deep->size() == 32 && deep->back().depth == 31);
  items[31].child = &items[32];
  CHECK(doc.outline() == limit);
  for (unsigned i = 0; i < 32; ++i) items[i].child = nullptr;
  for (unsigned i = 1; i < 4096; ++i) items[i - 1].next = &items[i];
  const auto wide = doc.outline();
  CHECK(wide && wide->size() == 4096 && wide->back().depth == 0);
  items[4095].next = &items[4096];
  CHECK(doc.outline() == limit);
  for (unsigned i = 0; i < 256; ++i) items[i].title.assign(4096, u'z');
  items[255].next = nullptr;
  CHECK(doc.outline()); // Exactly 1 MiB of UTF-8.
  items[255].next = &items[256];
  CHECK(doc.outline() == limit);
  root->next = nullptr;
  root->title.assign(1366, u'\u4e2d');
  CHECK(doc.outline() == limit); // UTF-8 expansion beyond 4096 bytes.
  root->title.assign(4097, u'a');
  CHECK(doc.outline() == limit);

  api->FPDFBookmark_GetTitle = [](Bookmark, void*, unsigned long) { return 3UL; };
  CHECK(doc.outline() == corrupt);
  api->FPDFBookmark_GetTitle = [](Bookmark, void*, unsigned long n) { return n ? 2UL : 4UL; };
  CHECK(doc.outline() == corrupt);
  api->FPDFBookmark_GetTitle = [](Bookmark, void*, unsigned long) { return 4UL; };
  CHECK(doc.outline() == corrupt); // Terminator missing.
  api->FPDFBookmark_GetTitle = [](Bookmark, void*, unsigned long) {
    return std::numeric_limits<unsigned long>::max() - 1;
  };
  CHECK(doc.outline() == limit);
  api->FPDFBookmark_GetTitle = [](Bookmark, void*, unsigned long) {
    ++title_calls;
    stop.request_stop();
    return 4UL;
  };
  CHECK(doc.outline(stop.get_token()) == cancelled && title_calls == 1);
  CHECK(doc.outline(stop.get_token()) == cancelled && title_calls == 1);
  CHECK(doc.page_size(0));
  return 0;
}
