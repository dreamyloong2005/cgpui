#include "cgpui/pdf/pdfium.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string_view>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
using namespace cgpui;
using namespace cgpui::pdf;

struct TempFile {
  fs::path path;
  ~TempFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};

fs::path environment(const fs::path& name) {
#ifdef _WIN32
  const auto* value = _wgetenv(name.c_str());
#else
  const auto* value = std::getenv(name.c_str());
#endif
  return value ? fs::path(value) : fs::path{};
}

bool blue(const DecodedImageBitmap& image, unsigned x, unsigned y) {
  const auto i = y * image.stride + 4 * x;
  const auto& p = image.pixels;
  return i + 3 < p.size() && p[i] < 50 && p[i + 1] > 85 && p[i + 1] < 150 &&
         p[i + 2] > 195 && p[i + 3] == 255;
}

bool second_worker(const fs::path& library, const fs::path& fixture) {
  auto provider = make_pdfium_provider(library);
  if (!provider || !(*provider)->open(fixture)) return false;
  auto last = (*provider)->render(299, 612, 792);
  if (!last || last->pixels.size() != 612 * 792 * 4) return false;
  const auto i = 60 * last->stride + 70 * 4;
  return last->pixels[i] > last->pixels[i + 2] && last->pixels[i + 3] == 255;
}
} // namespace

int main() {
  const auto missing = std::unexpected(PdfError::backend_unavailable);
  CHECK(make_pdfium_provider({}) == missing);
  CHECK(make_pdfium_provider("pdfium.dll") == missing);
  CHECK(make_pdfium_provider("libpdfium.so") == missing);
  CHECK(make_pdfium_provider(fs::temp_directory_path()) == missing);
  const auto id = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  const auto bad = fs::temp_directory_path() / ("cgpui-bad-pdf-" + id);
  CHECK(make_pdfium_provider(bad) == missing);
  const auto library = environment("CGPUI_PDFIUM");
  const auto fixture = environment("CGPUI_PDF_FIXTURE");
  if (library.empty() || fixture.empty()) {
    std::cout << "No PDFium fixture pair configured; exercised missing-provider paths only.\n";
    return 0;
  }
  auto provider = make_pdfium_provider(library);
  CHECK(provider);
  auto& doc = **provider;
  const auto cancelled = std::unexpected(PdfError::cancelled);
  const auto invalid = std::unexpected(PdfError::invalid_page);
  const auto limit = std::unexpected(PdfError::limit);
  std::stop_source stop;
  stop.request_stop();
  const auto token = stop.get_token();
  CHECK(!doc.page_count() && doc.page_size(0) == invalid);
  CHECK(doc.text_bounds(0, 0, 1) == invalid);
  CHECK(doc.open(fixture, token) == cancelled && !doc.page_count());
  CHECK(doc.open(bad) == std::unexpected(PdfError::io));
  CHECK(doc.open(fixture) && doc.page_count() == 300);
  const auto size = doc.page_size(299);
  CHECK(size && size->width == 612 && size->height == 792);
  CHECK(doc.page_size(300) == invalid && doc.render(300, 1, 1) == invalid);
  CHECK(doc.render(1, 0, 100) == limit && doc.render(0, 8193, 1) == limit);
  CHECK(doc.render(0, 8192, 2049) == limit && doc.render(0, 0xffffffffU, 0xffffffffU) == limit);
  CHECK(doc.render(0, 1, 1, 45) == std::unexpected(PdfError::unsupported));
  CHECK(doc.page_size(0, token) == cancelled && doc.render(0, 612, 792, 0, token) == cancelled);
  CHECK(doc.text(1, token) == cancelled && doc.links(1, token) == cancelled);
  CHECK(doc.text_bounds(299, 0, 1, token) == cancelled);
  CHECK(doc.text_layer(299, token) == cancelled && doc.text_layer(300) == invalid);
  CHECK(doc.text_bounds(300, 0, 1) == invalid);
  CHECK(doc.text_bounds(299, 4, 4) == invalid && doc.text_bounds(299, 4, 3) == invalid);
  CHECK(doc.text_bounds(299, 0, 4097) == limit);

  std::ofstream out(bad, std::ios::binary | std::ios::noreplace);
  CHECK(out);
  const TempFile owned{bad};
  out << "not a PDF";
  out.close();
  CHECK(out && doc.open(bad) == std::unexpected(PdfError::corrupt));
  CHECK(doc.page_count() == 300); // Failed replacement did not invalidate the live document.

  bool other_ok = false;
  std::jthread other([&] { other_ok = second_worker(library, fixture); });
  const auto first = doc.render(0, 612, 792);
  CHECK(first && first->width == 612 && first->height == 792 && first->stride == 2448);
  CHECK(first->format == ImageFormat::rgba8_unorm && first->pixels.size() == 612 * 792 * 4);
  CHECK(blue(*first, 70, 60));
  const auto rotated = doc.render(0, 792, 612, 90);
  CHECK(rotated && rotated->width == 792 && rotated->height == 612 && blue(*rotated, 731, 70));
  const auto first_text = doc.text(0), last_text = doc.text(299);
  CHECK(first_text && first_text->contains("CGPUI Page 1"));
  constexpr std::string_view title = "CGPUI Page 300";
  CHECK(last_text && last_text->contains(title));
  other.join();
  CHECK(other_ok);
  for (auto page : {0U, 1U, 299U}) {
    const auto layer = doc.text_layer(page);
    CHECK(layer && doc.text(page) == layer->text);
    const auto heading = "CGPUI Page " + std::to_string(page + 1);
    const auto start = layer->text.find(heading);
    CHECK(start != std::string::npos);
    std::size_t visible = 0, prior = 0;
    for (const auto& [begin, end, rect] : layer->boxes) {
      CHECK(prior <= begin && end == begin + 1 && end <= layer->text.size());
      prior = end;
      CHECK(layer->text[begin] > ' ' && rect.size.width > 0 && rect.size.height > 0);
      if (begin < start || begin >= start + heading.size()) continue;
      ++visible;
      CHECK(rect.origin.y > .12 && rect.origin.y < .16);
      if (begin == start) CHECK(rect.origin.x > .11 && rect.origin.x < .15);
      if (end == start + heading.size()) CHECK(rect.origin.x > .39 && rect.origin.x < .53);
    }
    CHECK(visible == heading.size() - 2);
  }
  const auto links = doc.links(299);
  CHECK(links && links->size() == 1 && links->front().uri == "https://example.invalid/page/300");
  const auto bounds = links->front().bounds;
  CHECK(bounds.origin.x >= 0 && bounds.origin.y >= 0 && bounds.size.width > 0 && bounds.size.height > 0);
  CHECK(bounds.origin.x + bounds.size.width <= 1 && bounds.origin.y + bounds.size.height <= 1);
  const auto begin = last_text->find(title), end = begin + title.size();
  CHECK(doc.text_bounds(299, last_text->size(), last_text->size() + 1) == invalid);
  const auto highlight = doc.text_bounds(299, begin, end);
  CHECK(highlight && highlight->size() == 1);
  const auto& box = highlight->front();
  // The title starts at (74, 131) on a 612 x 792 page, not in the footer link.
  CHECK(box.origin.x > .11 && box.origin.x < .15 && box.origin.y > .12 && box.origin.y < .16);
  CHECK(box.size.width > .32 && box.size.width < .45 && box.size.height > .02 && box.size.height < .06);
  const auto digits = doc.text_bounds(299, end - 3, end);
  CHECK(digits && digits->size() == 1);
  const auto& part = digits->front();
  CHECK(part.origin.x > box.origin.x + box.size.width * .65 && part.origin.y < .16);
  CHECK(part.size.width > .04 && part.size.width < .12);
  const auto again = doc.links(299);
  CHECK(again && again->size() == 1 && again->front().uri == links->front().uri);
  const auto& link = again->front().bounds;
  CHECK(link.origin.x == bounds.origin.x && link.origin.y == bounds.origin.y &&
        link.size.width == bounds.size.width && link.size.height == bounds.size.height);
  CHECK(doc.text(299) == last_text);
  provider->reset();
  CHECK(second_worker(library, fixture)); // Reinitialize after the last user releases the engine.
  return 0;
}
