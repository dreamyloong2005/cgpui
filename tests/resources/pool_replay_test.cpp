#include "cgpui/resources/images.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::resources;
using namespace std::chrono_literals;
struct Empty final : View {
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  TestApp app;
  const auto w = app.open_window({}, std::make_unique<Empty>());
  ImagePool pool({10}, {.slots = 2, .uploads_per_frame = 1});
  constexpr Demand a{1, Priority::visible, 0, 16}, b{2, Priority::secondary, 0, 16};
  constexpr Demand adjacent{1, Priority::adjacent, 0, 16};
  const auto layout = [&](int frame, std::initializer_list<Demand> plan) {
    w.window().with_context([&](WindowRuntimeContext cx) {
      cx.frame_index = frame;
      pool.update(cx, {plan.begin(), plan.size()}, [](Key key, std::stop_token) -> ImageResult {
        DecodedImageBitmap image{2, 2, 8};
        image.pixels.assign(16, static_cast<std::uint8_t>(key));
        return image;
      });
    });
  };
  const auto paint = [&](Key expected) {
    PaintList list;
    pool.flush(list);
    const auto uploads = list.image_uploads();
    if (!expected) return uploads.empty();
    return uploads.size() == 1 && uploads.front()->bitmap.pixels.front() == expected &&
           pool.find(expected) && pool.find(expected)->id == uploads.front()->id;
  };
  layout(1, {a, b});
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  while (pool.stats().entries != 2) {
    CHECK(std::chrono::steady_clock::now() < deadline);
    app.drain_task_completions();
    std::this_thread::sleep_for(1ms);
  }
  CHECK(paint(1));
  layout(2, {a, b});
  CHECK(paint(2) && pool.settled());
  const auto id = pool.find(1)->id;
  layout(122, {a, b});
  CHECK(pool.stats().ready == 2 && pool.find(1)); // Layout, stats and lookup are not paint.
  layout(123, {b, adjacent});
  CHECK(!pool.find(1) && !pool.find(2) && paint(2) && pool.settled());
  layout(124, {a, b});
  UploadBudget denied{16, 0};
  pool.reserve_uploads(denied);
  CHECK(denied.deferred == 1 && paint(0) && !pool.find(1) && !pool.settled());
  layout(125, {a, b});
  UploadBudget one{16, 1};
  pool.reserve_uploads(one);
  CHECK(!one.bytes && !one.slots && !one.deferred && paint(1) && pool.settled());
  CHECK(pool.find(1)->id == id);
  // B is still being drawn after A spent the only slot. Both ages reset.
  layout(245, {a, b});
  CHECK(paint(0) && pool.settled());
  layout(246, {});
  CHECK(paint(0));
  layout(366, {a, b});
  CHECK(!pool.stats().ready && paint(1) && !pool.settled());
  layout(367, {a, b});
  CHECK(paint(2) && pool.settled() && pool.stats().uploads == 6);
  CHECK(pool.stats().jobs.started == 2 && !pool.stats().evicted && pool.stats().resident == 32);
  return 0;
}
