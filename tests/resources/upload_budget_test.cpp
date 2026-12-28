#include "cgpui/resources/images.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <array>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;
struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  TestApp app;
  auto w = app.open_window(WindowOptions{}, std::make_unique<EmptyView>());
  ImagePool pages({10}, {.uploads_per_frame = 1}), tiles({20});
  const Demand wants[]{{2, Priority::secondary, 0, 16}, {1, Priority::visible, 0, 16}};
  const auto load = [](Key, std::stop_token) -> ImageResult {
    DecodedImageBitmap image{.width = 2, .height = 2, .stride = 8};
    image.pixels.assign(16, 255);
    return image;
  };
  const auto render = [&] {
    w.window().with_context([&](const ViewContext& cx) {
      pages.update(cx, wants, load);
      tiles.update(cx, wants, load);
    });
  };
  render();
  const auto until = std::chrono::steady_clock::now() + 5s;
  while (pages.stats().entries + tiles.stats().entries < 4) {
    CHECK(std::chrono::steady_clock::now() < until);
    app.drain_task_completions();
    std::this_thread::sleep_for(1ms);
  }
  // Reservations are ordered by the host, not by paint order. Page 2 is
  // deferred by its own pool, only tile 2 by the shared byte ceiling.
  render();
  UploadBudget bytes{47, 4};
  pages.reserve_uploads(bytes);
  tiles.reserve_uploads(bytes);
  CHECK(bytes.bytes == 15 && bytes.slots == 2 && bytes.deferred == 1);
  PaintList list;
  tiles.flush(list);
  pages.flush(list);
  CHECK(list.image_uploads().size() == 2 && tiles.find(1) && pages.find(1));
  CHECK(!tiles.find(2) && !pages.find(2));
  std::array<ImageResidency, 2> slots_used;
  CHECK(pages.residency(slots_used) == 2 && pages.residency({}) == 0);
  CHECK(pages.stats().visible == 2 && pages.stats().ready == 1);
  CHECK(slots_used[0].id != slots_used[1].id && slots_used[0].key != slots_used[1].key);
  for (const auto& slot : slots_used) {
    CHECK(slot.bytes == 16 && (slot.key == 1 || slot.key == 2));
    if (slot.key == 1) CHECK(slot.id == pages.find(1)->id);
  }
  list.clear();

  render();
  UploadBudget slots{128, 1};
  tiles.reserve_uploads(slots);
  pages.reserve_uploads(slots);
  CHECK(slots.bytes == 112 && slots.slots == 0 && slots.deferred == 1);
  pages.flush(list);
  tiles.flush(list);
  CHECK(list.image_uploads().size() == 1 && tiles.settled() && !pages.settled());
  list.clear();

  render();
  UploadBudget none{0, 2};
  pages.reserve_uploads(none);
  pages.flush(list);
  CHECK(list.image_uploads().empty() && none.deferred == 1 && none.slots == 2);
  render();
  pages.flush(list); // not opting in again restores the ordinary pool limits
  CHECK(list.image_uploads().size() == 1 && pages.settled());
  CHECK(pages.stats().jobs.started == 2 && tiles.stats().jobs.started == 2);
}
