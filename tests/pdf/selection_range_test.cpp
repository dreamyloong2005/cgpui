#include "../../src/pdf/reader_selection_range_internal.hpp"

#include <array>
#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::pdf;
using namespace cgpui::pdf::detail;

constexpr Rect a{{0.125F, 0.125F}, {0.125F, 0.125F}};
constexpr Rect b{{0.25F, 0.125F}, {0.125F, 0.125F}};
constexpr Rect c{{0.4375F, 0.125F}, {0.125F, 0.125F}};
constexpr Rect d{{0.125F, 0.5F}, {0.5F, 0.125F}};
constexpr Rect e{{0.75F, 0.5F}, {0.125F, 0.125F}};

auto select_one(const PdfTextLayer& layer, Point from = {}, Point to = {1, 1}) {
  return select_range({&layer, 1}, {3, from}, {3, to}, {});
}

PdfTextLayer separated(std::size_t count) {
  PdfTextLayer layer;
  layer.text.assign(count, 'x');
  for (std::size_t i = 0; i < count; ++i)
    layer.boxes.push_back({i, i + 1, i % 2 ? e : a});
  return layer;
}
} // namespace

int main() {
  // A wide ligature is one indivisible box, and spaces/CRLF survive
  // copying even though the provider returned no geometry for them.
  const PdfTextLayer page{"A中 X\r\nfi!", {
      {0, 1, a}, {1, 4, b}, {5, 6, c}, {8, 10, d}, {10, 11, e}}};
  auto result = select_one(page);
  CHECK(result && result->text == page.text && result->pages.size() == 1);
  const auto& run = result->pages.front();
  CHECK(run.page == 3 && run.begin == 0 && run.end == 11 && run.boxes.size() == 3);
  CHECK(run.boxes[0].origin.x == 0.125F && run.boxes[0].size.width == 0.4375F);
  for (bool reverse : {false, true}) {
    const Point left{0.25F, 0.18F}; // shared edge belongs to the second box
    const Point right{0.62F, 0.56F}; // nearer !'s centre but inside fi
    result = select_one(page, reverse ? right : left, reverse ? left : right);
    CHECK(result && result->text == "中 X\r\nfi");
    const auto& p = result->pages.front();
    CHECK(p.begin == 1 && p.end == 10 && p.boxes.size() == 2);
  }
  result = select_one(page, {0.41F, 0}, {0.41F, 0});
  CHECK(result && result->text == "X");
  // On a tall sheet the x gap to the first glyph costs many fewer
  // logical pixels than the (smaller, normalized) y gap to the second.
  const PdfTextLayer tall{"ab", {{0, 1, a}, {1, 2, d}}};
  PageTarget point{0, {0.5F, 0.30F}, {{}, {1, 1}}, {100, 800}};
  result = select_range({&tall, 1}, point, point, {});
  CHECK(result && result->text == "a");
  point.visible = {{0, 0.25F}, {1, 0.75F}};
  result = select_range({&tall, 1}, point, point, {});
  CHECK(result && result->text == "b"); // the other box only touches the clip
  result = select_one({"a\nb", {{0, 1, a}, {2, 3, b}}});
  CHECK(result && result->pages.front().boxes.size() == 2);
  result = select_one({"abc", {{0, 1, c}, {1, 2, b}, {2, 3, a}}});
  CHECK(result && result->text == "abc" && result->pages.front().boxes.size() == 1);

  // Equal ink rectangles cannot identify which logical box is active.
  // Never use a geometric hit as a fallback for a bad ordinal.
  const PdfTextLayer same{"  A海 fi ", {{2, 3, c}, {3, 6, c}, {7, 9, c}}};
  const auto by_box = [&](BoxRange keys) {
    return select_range({&same, 1}, {9}, {9}, {}, keys);
  };
  result = by_box({BoxRange::last, 1});
  CHECK(result && result->text == "海 fi" && result->pages[0].boxes.size() == 1);
  CHECK(result->anchor.index == 2 && result->head.index == 1 && result->head.count == 3);
  CHECK(by_box({0, 3}) == std::unexpected(PdfError::invalid_page));
  result = by_box({2, 2});
  CHECK(result && result->text == "fi");

  const std::array<PdfTextLayer, 4> layers{page, {}, {" full ", {{1, 5, a}}}, page};
  const PageTarget first{99'996, d.origin}, last{99'999, b.origin};
  for (bool reverse : {false, true}) {
    result = select_range(layers, reverse ? last : first, reverse ? first : last, {});
    CHECK(result && result->text == "fi!\n\n full \nA中" && result->pages.size() == 4);
    const auto& p = result->pages;
    CHECK(p[0].page == first.page && p[0].begin == 8 && p[0].end == 11);
    CHECK(p[1].boxes.empty() && p[1].begin == 0 && p[1].end == 0);
    CHECK(p[2].begin == 0 && p[2].end == 6 && p[2].boxes.size() == 1);
    CHECK(p[3].page == last.page && !p[3].begin && p[3].end == 4);
  }
  const std::array<PdfTextLayer, 8> blanks{};
  result = select_range(blanks, {7}, {0}, {});
  CHECK(result && result->text.empty() && result->pages.empty());
  CHECK(select_one({"text", {}}) == std::unexpected(PdfError::unsupported));

  const auto invalid = std::unexpected(PdfError::invalid_page);
  const auto corrupt = std::unexpected(PdfError::corrupt);
  const auto limit = std::unexpected(PdfError::limit);
  constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
  CHECK(select_range({}, {}, {}, {}) == invalid);
  CHECK(select_range(layers, first, first, {}) == invalid);
  CHECK(select_range(blanks, {}, {8}, {}) == limit);
  CHECK(select_range(blanks, {0xffffffffU}, {}, {}) == invalid);
  CHECK(select_one(page, {nan, 0}) == invalid && select_one(page, {}, {-1, 0}) == invalid);
  CHECK(select_one({"\xc0\x80", {{0, 2, a}}}) == corrupt);
  CHECK(select_one({std::string("x\0y", 3), {{0, 1, a}, {2, 3, b}}}) == corrupt);
  CHECK(select_one({"中", {{1, 3, a}}}) == corrupt && select_one({"中", {{0, 2, a}}}) == corrupt);
  CHECK(select_one({"x", {{0, 0, a}}}) == corrupt && select_one({"x", {{0, 2, a}}}) == corrupt);
  CHECK(select_one({"abc", {{0, 2, a}, {1, 3, b}}}) == corrupt);
  CHECK(select_one({"ab", {{1, 2, a}, {0, 1, b}}}) == corrupt);
  for (auto bad : {Rect{}, Rect{{-1, 0}, {1, 1}}, Rect{{nan, 0}, {1, 1}},
                   Rect{{0, 0}, {1, nan}}, Rect{{0, 0}, {1, -1}}, Rect{{0, 0.1F}, {1, 1}}})
    CHECK(select_one({"ab", {{0, 1, a}, {1, 2, bad}}}, {}, {}) == corrupt);
  std::stop_source stop;
  stop.request_stop();
  CHECK(select_range(layers, first, last, stop.get_token()) == std::unexpected(PdfError::cancelled));

  constexpr std::size_t bytes = 1024 * 1024;
  std::array<PdfTextLayer, 2> large{};
  large[0] = {std::string(bytes, 'y'), {{0, bytes, a}}};
  CHECK(select_one(large[0]));
  CHECK(select_range(large, {}, {1}, {}) == limit); // separator counts too
  large[0].text.push_back('z');
  CHECK(select_one(large[0]) == limit);

  // Keep the dense page in the middle to include every box, including
  // repeated screen coordinates, without relying on nearest-hit ties.
  std::array<PdfTextLayer, 3> dense{};
  dense[1] = separated(4096);
  result = select_range(dense, {}, {2}, {});
  CHECK(result && result->pages[1].boxes.size() == 4096);
  dense[2] = {"a", {{0, 1, a}}};
  CHECK(select_range(dense, {}, {2}, {}) == limit);
  dense[1].text.assign(65'536, 'x');
  auto& boxes = dense[1].boxes;
  boxes.clear();
  for (std::size_t i = 0; i < 65'536; ++i) boxes.push_back({i, i + 1, a});
  result = select_range(dense, {}, {2}, {});
  CHECK(result && result->pages[1].boxes.size() == 1);
  dense[1].text.push_back('x');
  boxes.push_back({65'536, 65'537, b});
  CHECK(select_range(dense, {}, {2}, {}) == limit);
  return 0;
}
