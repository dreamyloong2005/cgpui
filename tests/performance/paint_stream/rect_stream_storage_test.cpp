// P5: count ordinary new requests, not time, resident memory or GPU work.
#include "rect_stream.hpp"
#include "../../../src/ui/ui_paint_internal.hpp"

#include <cstdlib>
#include <iostream>
#include <new>

namespace {
struct Requests {
  std::size_t calls = 0, bytes = 0, fail_at = 0;
};
thread_local Requests* active = nullptr;
struct Scope {
  explicit Scope(Requests& requests) { active = &requests; }
  ~Scope() { active = nullptr; }
};
} // namespace

void* operator new(std::size_t size) {
  if (active) {
    if (++active->calls == active->fail_at) throw std::bad_alloc{};
    active->bytes += size;
  }
  if (void* data = std::malloc(size ? size : 1)) return data;
  throw std::bad_alloc{};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {
using namespace cgpui;
using lab::paint_stream::RectStream;
constexpr std::size_t budget = 2 * 1024 * 1024;

struct Counter final : RenderFrame {
  std::size_t solid = 0, rounded = 0;
  void draw_rect(const SolidRect&) override { ++solid; }
  void draw_rounded_rect(const RoundedRectDraw&) override { ++rounded; }
  void clear(Color) override { std::abort(); }
  Result<void> present() override { std::abort(); }
};

auto pack(const PaintList& source, Requests& requests) {
  Scope scope(requests);
  return RectStream::pack(source, budget);
}

bool measure(std::size_t count, bool alternate, bool stacked) {
  PaintList source;
  constexpr Rect bounds{{1, 1}, {8, 8}};
  if (stacked) {
    source.push_clip(bounds);
    source.push_metadata({.opacity = .5F});
  }
  Requests build, direct, packed, replay;
  {
    Scope scope(build);
    for (std::size_t i = 0; i < count; ++i) {
      if (alternate && i % 2) source.fill_rounded_rect(bounds, {}, BorderRadii::all(2));
      else source.fill_rect(bounds, {});
    }
  }
  Counter original, played;
  {
    Scope scope(direct);
    for (const auto& command : source.commands()) submit_paint_command_to_frame(original, command, nullptr);
  }
  const auto stream = pack(source, packed);
  if (!stream || !packed.calls || stream->inline_bytes() >= count * sizeof(PaintCommand)) return false;
  {
    Scope scope(replay);
    stream->replay(played);
  }
  const auto rounded = alternate ? count / 2 : 0;
  if (replay.calls || played.rounded != rounded || played.solid != count - rounded ||
      played.solid != original.solid || played.rounded != original.rounded) return false;
  // Inject at every request in a short case including the nested stack copies.
  if (stacked) {
    for (std::size_t n = 1; n <= packed.calls; ++n) {
      Requests fail{.fail_at = n};
      if (pack(source, fail) || fail.calls != n || source.commands().size() != count) return false;
    }
    if (!RectStream::pack(source, budget)) return false;
  }
  // Reject even a late unsupported command or a one-byte shortage before
  // allocating a prefix that the fallback path would have to discard.
  Requests rejected;
  {
    Scope scope(rejected);
    if (RectStream::pack(source, stream->inline_bytes() - 1)) return false;
  }
  source.draw_backdrop_blur(bounds, {}, 2);
  if (pack(source, rejected) || rejected.calls) return false;
  std::cout << "RECT_STREAM commands=" << count << " rounded=" << rounded << " stacked=" << stacked
            << " source_inline=" << count * sizeof(PaintCommand) << " packed_inline=" << stream->inline_bytes()
            << " build_calls=" << build.calls << " build_bytes=" << build.bytes
            << " direct_calls=" << direct.calls << " direct_bytes=" << direct.bytes
            << " pack_calls=" << packed.calls << " pack_bytes=" << packed.bytes
            << " replay_calls=" << replay.calls << " replay_bytes=" << replay.bytes << '\n';
  return true;
}
} // namespace

int main() {
  if (!measure(1001, false, false)) return 1;
  if (!measure(1001, true, false)) return 2;
  if (!measure(7, true, true)) return 3;
}
