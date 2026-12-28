#include "row_writer.hpp"
#include "../../../src/ui/paint_reservation_internal.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"

#include <cstdlib>
#include <iostream>
#include <new>

namespace {
// In this executable only. Pre-measure fonts and create the sink before
// counting ordinary allocations; no renderer cache, pixels or GPU here.
struct Requests { std::size_t calls = 0, bytes = 0, fail_at = 0; };
thread_local Requests* active = nullptr;
auto count(Requests& requests, auto operation) {
  struct Reset { ~Reset() { active = nullptr; } } reset;
  active = &requests;
  return operation();
}
} // namespace

void* operator new(std::size_t bytes) {
  if (active) {
    if (++active->calls == active->fail_at) throw std::bad_alloc{};
    active->bytes += bytes;
  }
  if (auto* ptr = std::malloc(bytes ? bytes : 1)) return ptr;
  throw std::bad_alloc{};
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

namespace {
using namespace cgpui;
using namespace lab::paint_stream;

struct Sink final : RenderFrame {
  std::size_t solids = 0, glyphs = 0, texts = 0, images = 0;
  void clear(Color) override { std::abort(); }
  Result<void> present() override { std::abort(); }
  void draw_rect(const SolidRect&) override { ++solids; }
  void draw_text(const TextDraw& text) override { ++texts; glyphs += text.glyphs.size(); }
  void draw_image(const ImageDraw&) override { ++images; }
};

bool trial(std::size_t rows, bool stacked, std::string_view label) {
  const auto text = measure_text(label, {}, 14);
  const ImageAssetDescriptor icon{.id = {27}, .logical_size = {8, 8}, .pixel_width = 8,
                                  .pixel_height = 8, .stride = 32, .byte_size = 256};
  const auto paint = [&](auto& list) {
    if (stacked) {
      list.push_clip({{0, 0}, {384, 8192}});
      list.push_metadata({.opacity = .875F});
    }
    list.fill_rect({{0, 0}, {384, 8192}}, {.a = 1});
    for (std::size_t row = 0; row < rows; ++row) {
      const auto y = float(row * 30);
      list.fill_rect({{0, y}, {384, 30}}, {.a = .5F});
      list.draw_image({{4, y + 2}, {18, 18}}, icon);
      list.fill_measured_text({{26, y}, {340, 24}}, {.a = 1}, text);
      list.fill_rect({{0, y + 29}, {384, 1}}, {.a = .75F});
    }
    if (stacked) { list.pop_metadata(); list.pop_clip(); }
  };
  const auto n = 1 + 4 * rows;
  const auto budget = n * sizeof(PaintCommand);
  const RowCounts exact{2 * rows + 1, rows, rows};
  PaintList list, reserved;
  Requests fresh, reserve, write, hinted, submit, replay;
  count(fresh, [&] { paint(list); });
  if (!count(reserve, [&] {
        if (!RuntimePaintReservation::apply(reserved, n)) return false;
        paint(reserved);
        return true;
      }) || list.commands().size() != n || reserved.commands().size() != n) return false;
  const auto stream = count(write, [&] { return RowWriter::record(budget, paint); });
  const auto known = count(hinted, [&] { return RowWriter::record(budget, paint, exact); });
  if (!stream || !known || stream->size() != n || known->size() != n ||
      stream->inline_bytes() != known->inline_bytes() || known->inline_bytes() >= budget ||
      hinted.bytes < known->inline_bytes() || reserve.bytes < budget) return false;
  Sink a, b;
  count(submit, [&] {
    for (const auto& command : list.commands()) submit_paint_command_to_frame(a, command, nullptr);
  });
  count(replay, [&] { stream->replay(b); });
  for (const auto* sink : {&a, &b})
    if (sink->solids != exact.solids || sink->texts != rows || sink->images != rows ||
        !sink->glyphs || sink->glyphs != a.glyphs) return false;
  if (replay.calls || !submit.bytes) return false;
  std::size_t injected = 0;
#if !defined(_ITERATOR_DEBUG_LEVEL) || _ITERATOR_DEBUG_LEVEL == 0
  // Debug iterators may allocate inside noexcept library moves. Inject only
  // on the ordinary path. Catch inside the painter to test failed publication.
  if (rows == 1) {
    for (std::size_t i = 1; i <= write.calls; ++i) {
      Requests failed{.fail_at = i};
      const auto result = count(failed, [&] {
        return RowWriter::record(budget, [&](auto& list) {
          try { paint(list); } catch (const std::bad_alloc&) {}
        });
      });
      if (result || failed.calls != i) return false;
      ++injected;
    }
  }
#endif
  std::cout << "ROW_WRITE commands=" << n << " stacked=" << stacked << " glyphs=" << a.glyphs
            << " list_inline=" << budget << " inline=" << stream->inline_bytes() << " injected=" << injected;
  const auto report = [](const char* phase, Requests r) {
    std::cout << ' ' << phase << "_calls=" << r.calls << ' ' << phase << "_bytes=" << r.bytes;
  };
  report("fresh", fresh); report("reserve", reserve); report("submit", submit);
  report("write", write); report("exact", hinted); report("replay", replay);
  std::cout << '\n';
  return true;
}
} // namespace

int main() {
  if (!trial(1, true, "A label beyond inline storage")) return 1;
  if (!trial(250, false, "A")) return 2;
  if (!trial(250, true, "A")) return 3;
  if (!trial(250, true, "A label beyond inline storage")) return 4;
  return 0;
}
