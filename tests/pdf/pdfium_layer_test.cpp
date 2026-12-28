#include "pdfium_stub.hpp"

#include <iostream>
#include <iterator>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::pdf;
using namespace cgpui::pdf::pdfium;
using namespace cgpui::pdf::pdfium::stub;

constexpr unsigned codes[]{0, 'A', ' ', 0xd83d, 0xde80, 0, 0xe9, 0x597d, 0x1f680, 0xd800,
                           '\t', '\r', '\n', 0xa0, 0x3000, 0x200b, 'Z', 0xd83d, 0xde80};
int count = static_cast<int>(std::size(codes)), calls = 0;
std::stop_source stop;

int character(TextPage, int i, double* left, double* right, double* bottom, double* top) {
  ++calls;
  *left = i == 4 ? 3 : 1;
  *right = *left + 2;
  *bottom = 4;
  *top = 6;
  if (i == 6 || i == 17) return 0;
  if (i == 7) *left = *right;
  if (i == 8) *bottom = std::numeric_limits<double>::infinity();
  if (i == 16) *bottom = -1;
  return 1;
}
} // namespace

int main() {
  auto api = fake_library();
  api->FPDFText_CountChars = [](TextPage) { return count; };
  api->FPDFText_GetUnicode = [](TextPage, int i) { return codes[i]; };
  Provider provider(api);
  PdfDocumentProvider& doc = provider;
  const auto invalid = std::unexpected(PdfError::invalid_page);
  const auto unsupported = std::unexpected(PdfError::unsupported);
  const auto limit = std::unexpected(PdfError::limit);
  const auto cancelled = std::unexpected(PdfError::cancelled);
  CHECK(doc.text_layer(0) == invalid && open_document(doc, "cgpui-layer-"));
  CHECK(doc.text_layer(1) == invalid && doc.text_layer(0) == unsupported);
  CHECK(doc.text(0) && !layers);
  api->FPDFText_GetCharBox = character;
  const auto plain = doc.text(0);
  CHECK(plain && !calls && doc.text_bounds(0, 0, 1) == unsupported);
  const auto layer = doc.text_layer(0);
  CHECK(layer && layer->text == *plain && !layers);
  // NULs disappear; separators, unboxed characters and malformed surrogates
  // stay in the UTF-8 stream. Neither whitespace nor NULs request geometry.
  CHECK(calls == 10 && layer->boxes.size() == 5);
  const auto& boxes = layer->boxes;
  CHECK(boxes[0].begin == 0 && boxes[0].end == 1);
  CHECK(boxes[1].begin == 2 && boxes[1].end == 6);
  const auto& pair = boxes[1].bounds;
  CHECK(pair.origin.x == .5 && pair.origin.y == .125 && pair.size.width == .25 && pair.size.height == .5);
  CHECK(boxes[2].begin == 15 && boxes[2].end == 18 && plain->substr(15, 3) == "\xef\xbf\xbd");
  CHECK(boxes[3].begin == plain->find('Z') && boxes[3].end == boxes[3].begin + 1);
  CHECK(boxes[3].bounds.origin.x == 0 && boxes[3].bounds.size.width == .75);
  CHECK(boxes[4].begin == boxes[3].end && boxes[4].end == plain->size());
  CHECK(boxes[4].bounds.size.height == .25); // Only the second surrogate had a box.

  count = 0;
  const auto empty = doc.text_layer(0);
  CHECK(empty && empty->text.empty() && empty->boxes.empty());
  count = 1'000'001;
  CHECK(doc.text_layer(0) == limit);
  count = 65'536;
  api->FPDFText_GetUnicode = [](TextPage, int) { return static_cast<unsigned>('A'); };
  api->FPDFText_GetCharBox = [](TextPage t, int, double* l, double* r, double* b, double* h) {
    return character(t, 1, l, r, b, h);
  };
  const auto full = doc.text_layer(0);
  CHECK(full && full->boxes.size() == 65'536);
  ++count;
  CHECK(doc.text_layer(0) == limit);
  count = 262'144;
  api->FPDFText_GetUnicode = [](TextPage, int) { return 0x1f680U; };
  api->FPDFText_GetCharBox = [](TextPage, int, double*, double*, double*, double*) { return 0; };
  const auto bytes = doc.text_layer(0);
  CHECK(bytes && bytes->text.size() == 1024 * 1024 && bytes->boxes.empty());
  ++count;
  CHECK(doc.text_layer(0) == limit && doc.text(0)); // Extraction has its own budget.
  count = 2;
  calls = 0;
  api->FPDFText_GetCharBox = [](TextPage, int, double*, double*, double*, double*) {
    ++calls;
    stop.request_stop();
    return 0;
  };
  CHECK(doc.text_layer(0, stop.get_token()) == cancelled && calls == 1);
  CHECK(doc.text_layer(0, stop.get_token()) == cancelled && calls == 1); // Already stopped.
  api->FPDF_GetDocPermissions = [](Document) { return 0UL; };
  CHECK(doc.text_layer(0) == unsupported && calls == 1 && !layers);
  return 0;
}
