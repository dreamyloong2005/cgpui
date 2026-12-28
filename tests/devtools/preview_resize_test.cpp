#include "../../examples/inspector/preview_host.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace {
using namespace cgpui;

class Host final : public View {
 public:
  WindowRuntime* runtime = nullptr;
  AnyElement render(ViewContext& cx) override {
    runtime = &cx.runtime;
    return {};
  }
  void paint(PaintList&, Size) override {}
};
} // namespace

int main() {
  TestApp app;
  auto host = app.open_window({}, std::make_unique<Host>());
  host.draw_frame();
  auto& runtime = *host.root_view_as<Host>()->runtime;
  auto first = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto second = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  inspector::PreviewHost preview(runtime, first.runtime_id(), second.runtime_id(), false);
  // Ordered first draws allocate generations 1,2 in this new observer session.
  first.draw_frame();
  second.draw_frame();
  const auto a = std::to_string(first.runtime_id().value) + " 1 ";
  const auto b = std::to_string(second.runtime_id().value) + " 2 ";
  auto response = [&] {
    for (int i = 0; i != 4; ++i)
      if (auto reply = preview.poll()) return reply->header;
    return std::string{};
  };
  preview.start("CG1 1 200 " + a + "tree");
  if (!response().contains(" ok frame=1 ")) return 1;
  first.simulate_resize({900, 540}, {1.5f});
  const auto count = first.render_snapshot().present_count;
  preview.start("CG1 2 200 " + a + "tree");
  const auto resized = response();
  if (!resized.contains(" ok frame=2 ") || !resized.contains("viewport=600.000000,360.000000") ||
      first.render_snapshot().present_count != count + 1) return 2;
  preview.start("CG1 3 200 " + a + "pick 300 215");
  if (!response().contains(" ok hit=demo/slider ") || first.render_snapshot().present_count != count + 1) return 3;
  second.simulate_resize({360, 210}, {1});
  preview.start("CG1 4 200 " + b + "wait 2 25");
  if (!response().contains(" ok frame=2 ")) return 4;
  // Even an unchanged patch requires a current successful frame in B.
  second.simulate_resize({400, 240}, {1});
  preview.start("CG1 5 200 " + a + R"(reload {"schema":1,"scene":"progress"})");
  if (!response().contains(" ok revision=0 frame=2 other=3")) return 5;
  first.simulate_resize({0, 0}, {1});
  const auto before = first.render_snapshot().begin_frame_count;
  preview.start("CG1 6 200 " + a + "tree");
  if (!response().empty() || !preview.busy() || first.render_snapshot().begin_frame_count != before) return 6;
  first.simulate_resize({400, 240}, {1});
  // A restore (unlike an ordinary resize) enqueues a runtime-owned deferred redraw.
  app.run_until_parked();
  if (!response().contains(" ok frame=3 ") || preview.busy()) return 7;
  preview.start("CG1 7 200 " + b + "act demo/slider right trace");
  const auto moved = response();
  if (!moved.contains(" percent=75 focused=1 ") || !moved.contains(" dispatch=")) return 8;
  preview.start("CG1 8 200 " + b + "act demo/slider left");
  const auto plain = response();
  if (!plain.contains(" percent=25 focused=1 ") || plain.contains(" dispatch=")) return 9;
  preview.start("CG1 9 200 " + a + "act demo/slider right trace trace");
  if (!response().ends_with(" action")) return 10;
  return 0;
}
