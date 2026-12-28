#include "window_runtime_test_support.hpp"

#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <functional>
#include <stdexcept>

namespace {
using namespace cgpui;
std::function<void()> draw;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

class Root final : public View {
 public:
  AnyElement render(ViewContext& context) override {
    WidgetTreeBuilder tree(context);
    ElementId slider;
    tree.add(tree.root(), WidgetNode{.role = AccessibilityRole::slider, .name = "Root slider",
        .bounds = {{40, 12}, {60, 24}}}, true, &slider);
    tree.install(context);
    FrameObserver::tag(context, slider, "progress");
    return {};
  }
  void paint(PaintList&, Size) override {}
};

class PresentFrame final : public RenderFrame {
 public:
  explicit PresentFrame(bool fail) : fail_(fail) {}
  void clear(Color) override {}
  void draw_rect(const SolidRect&) override {}
  Result<void> present() override {
    if (fail_) return std::unexpected(Error{ErrorCode::frame_retry_required, "retry"});
    return {};
  }
 private:
  bool fail_;
};

class PresentRenderer final : public Renderer {
 public:
  bool fail = false;
  Result<void> resize(Size, DpiScale) override { return {}; }
  Result<std::unique_ptr<RenderFrame>> begin_frame() override {
    return std::make_unique<PresentFrame>(fail);
  }
};
} // namespace

int main() {
  RuntimeFixture fixture;
  Root view;
  PresentRenderer renderer;
  WindowRuntime runtime(fixture.app, view, [&](const RenderSurfaceDescriptor&) {
    return Result<Renderer*>{&renderer};
  });
  FrameObserver observer(runtime);
  const auto id = runtime.root_window_runtime_id();
  int renders = 0, frames = 0;
  runtime.set_after_render_callback([&](const ViewContext&, const RenderRecord&) {
    ++renders;
    observer.set_resource_revision(renders);
    check(!observer.latest(id) && observer.status(id) == ObservationStatus::pending, "early publish");
  });
  runtime.set_after_frame_callback([&](const ViewContext&) {
    ++frames;
    const auto sample = observer.latest(id);
    check(sample && sample->nodes.size() == 2 && sample->statistics.present_count == 1, "missing frame");
    check(sample->resource_revision == renders - 1, "revision changed during draw");
    const auto& node = sample->nodes[1];
    check(node.source == NodeSource::widget && node.key == "progress" &&
          node.bounds && node.bounds->origin.x == 40, "installed widget tree");
  });
  fixture.app.on_run = [] { draw(); };
  std::shared_ptr<const FrameSample> previous;
  draw = [&] {
    check(runtime.try_draw_frame().has_value(), "first frame");
    auto frame = observer.latest(id);
    check(frame && frame->key.present_sequence == 1, "initial sequence");
    if (previous) {
      check(frame->key.generation != previous->key.generation &&
            !observer.resolve({previous->key, 1}), "generation reused");
    }
    renderer.fail = true;
    check(!runtime.try_draw_frame() && !observer.latest(id) &&
          observer.status(id) == ObservationStatus::failed, "failed present was published");
    renderer.fail = false;
    check(runtime.try_draw_frame().has_value(), "retry");
    previous = observer.latest(id);
    check(previous && previous->key.present_sequence == 2 &&
          !observer.resolve({frame->key, 1}), "advanced on failed present");
  };
  for (int i = 0; i < 2; ++i) {
    check(runtime.run({}, {.request_initial_redraw = false}) == 0, "runtime");
    check(!observer.latest(id) && previous->nodes[1].name == "Root slider", "retired frame");
  }
  draw = {};
  return renders == 6 && frames == 4 ? 0 : 1;
}
