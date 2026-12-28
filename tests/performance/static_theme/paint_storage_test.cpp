// P5: isolate command storage from tree installation, submission and desktop admission.
#include "scene.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>

namespace {
struct Storage {
  std::size_t calls = 0, bytes = 0, address_changes = 0, relocated = 0;
};
thread_local Storage* active = nullptr;
struct Count {
  explicit Count(Storage& storage) { active = &storage; }
  ~Count() { active = nullptr; }
};
} // namespace

void* operator new(std::size_t bytes) {
  void* data = std::malloc(bytes ? bytes : 1);
  if (!data) throw std::bad_alloc{};
  if (active) {
    ++active->calls;
    active->bytes += bytes;
  }
  return data;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

namespace {
using namespace cgpui;

// Do not retain a span or a pointer across a push. Count the commands
// already present when the observed base address changes, not memcpy bytes.
bool replay(const PaintList& source, PaintList& dest, Storage& storage) {
  if (!dest.commands().empty()) return false;
  std::uintptr_t last = 0;
  std::size_t n = 0;
  Count count(storage);
  for (const auto& command : source.commands()) {
    if (command.kind != PaintCommandKind::solid_rect || command.clip_rect ||
        command.metadata != PaintMetadata{}) return false;
    dest.fill_rect(command.solid_rect.rect, command.solid_rect.color);
    const auto address = reinterpret_cast<std::uintptr_t>(dest.commands().data());
    if (n && address != last) {
      ++storage.address_changes;
      storage.relocated += n;
    }
    last = address;
    if (dest.commands().size() != ++n) return false;
  }
  return n == 1001;
}

bool matches(const PaintList& source, const PaintList& dest) {
  if (source.commands().size() != dest.commands().size()) return false;
  for (std::size_t i = 0; i < source.commands().size(); ++i) {
    const auto& a = source.commands()[i].solid_rect;
    const auto& command = dest.commands()[i];
    const auto& b = command.solid_rect;
    if (command.kind != PaintCommandKind::solid_rect || command.clip_rect ||
        command.metadata != PaintMetadata{} ||
        a.rect.origin.x != b.rect.origin.x || a.rect.origin.y != b.rect.origin.y ||
        a.rect.size.width != b.rect.size.width || a.rect.size.height != b.rect.size.height ||
        a.color.r != b.color.r || a.color.g != b.color.g || a.color.b != b.color.b || a.color.a != b.color.a)
      return false;
  }
  return true;
}
} // namespace

int main() {
  using namespace cgpui;
  using namespace lab::static_theme;
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<Scene>(Scenario::stable));
  auto scene = std::make_unique<Scene>(Scenario::alternate);
  PaintList retained;
  for (unsigned i = 0; i < 3; ++i) {
    if (i) scene->advance();
    window.window().with_context([&](ViewContext cx) { (void)scene->render_static(cx); });
    PaintList source, fresh;
    scene->paint(source, {400, 240});
    if (!scene->valid_frame(i) || scene->dark() != (i == 1)) return 1;
    Storage cold, warm;
    if (!replay(source, fresh, cold) || !matches(source, fresh)) return 2;
    if (!i && !replay(source, retained, warm)) return 3;
    retained.clear(); // Release payloads, retain capacity; neither operation is timed.
    warm = {};
    if (!replay(source, retained, warm) || !matches(source, retained)) return 4;
    if (!cold.calls || warm.bytes > cold.bytes || warm.address_changes) return 5;
    std::cout << "PAINT_STORAGE frame=" << i << " commands=" << source.commands().size()
              << " command_size=" << sizeof(PaintCommand) << " solid_size=" << sizeof(SolidRect)
              << " fresh_calls=" << cold.calls << " fresh_bytes=" << cold.bytes
              << " address_changes=" << cold.address_changes << " relocated=" << cold.relocated
              << " cleared_calls=" << warm.calls << " cleared_bytes=" << warm.bytes << '\n';
  }
}
