// Count ordinary C++ allocations made by this thread only. In particular,
// this does not measure the DirectWrite DLL's internal heap, RSS or GPU use.
#include "cgpui/renderer/text/text_layout.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>

namespace {
thread_local std::size_t* requested;
}

void* operator new(std::size_t n) {
  auto* p = std::malloc(n ? n : 1);
  if (!p) throw std::bad_alloc{};
  if (requested) *requested += n;
  return p;
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {
using namespace cgpui;

// Repeated R/R/EN/R/L forces small items in one long paragraph.
std::size_t sample(std::size_t count) {
  const FontDescriptor font{.family = "Segoe UI"};
  const auto left = shape_text("(", font);
  const auto right = shape_text(")", font);
  if (left.glyphs.size() != 1 || right.glyphs.size() != 1 ||
      left.glyphs[0].glyph_id == right.glyphs[0].glyph_id) return 0;
  std::string text;
  for (std::size_t i = 0; i < count; ++i) text += "א(1)a";
  clear_text_shape_cache();
  std::size_t bytes = 0;
  const auto begin = std::chrono::steady_clock::now();
  requested = &bytes;
  const auto run = shape_text(text, font);
  requested = nullptr;
  const auto elapsed = std::chrono::steady_clock::now() - begin;
  if (run.text != text || run.used_backend != TextShapingBackend::directwrite ||
      run.glyphs.size() != count * 5 || !run.missing_glyphs.empty()) return 0;
  for (std::size_t i = 0; i < count; ++i) {
    const auto& open = run.glyphs[i * 5 + 1];
    const auto& close = run.glyphs[i * 5 + 3];
    if (open.byte_offset != i * 6 + 2 || close.byte_offset != i * 6 + 4 ||
        open.glyph_id != right.glyphs[0].glyph_id || close.glyph_id != left.glyphs[0].glyph_id) return 0;
  }
  std::cout << "repeat=" << count << " glyphs=" << run.glyphs.size()
            << " bytes=" << bytes << " us="
            << std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count() << '\n';
  return bytes;
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  if (!sample(8)) return 1;
  const auto small = sample(256);
  const auto large = sample(1024);
  // Four times the text should not incur sixteen times the requests.
  // Allow headroom for allocator rounding. Wall time is diagnostic only.
  return small && large && large <= 6 * small ? 0 : 2;
}
