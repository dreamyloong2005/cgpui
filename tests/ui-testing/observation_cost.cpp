// Fixed TestApp workload. Keep the observed and control instances warm and
// alternate the order within each pair. No readback or native frame pacing.
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>

namespace {
using namespace cgpui;
constexpr std::size_t count = 1000, warmup = 32, pairs = 240;
constexpr Size viewport{1200, 800};

Rect bounds(std::size_t i) {
  return {{float(i % 40) * 30, float(i / 40) * 32}, {30, 32}};
}

class StaticScene final : public View {
 public:
  StaticScene() {
    nodes_[0] = {.id = {1}, .children = {0, count - 1}, .bounds = {{}, viewport}};
    for (std::uint32_t i = 1; i < count; ++i) {
      children_[i - 1] = {i + 1};
      nodes_[i] = {.id = {i + 1}, .parent_id = {1}, .kind = StaticElementKind::text,
                   .bounds = bounds(i - 1), .text = "Row"};
    }
  }
  bool supports_static_render() const override { return true; }
  StaticElementTreeView render_static(ViewContext&) override { return {nodes_, children_, {1}}; }
  void paint(PaintList&, Size) override {}

 private:
  std::array<StaticElementNode, count> nodes_{};
  std::array<ElementId, count - 1> children_{};
};

class WidgetScene final : public View {
 public:
  AnyElement render(ViewContext& context) override {
    WidgetTreeBuilder builder(context);
    for (std::size_t i = 1; i < count; ++i) {
      builder.add(builder.root(), {.role = AccessibilityRole::label, .name = "Row",
                                    .bounds = bounds(i - 1)});
    }
    builder.install(context);
    return {};
  }
  void paint(PaintList&, Size) override {}
};

using Times = std::array<std::int64_t, pairs>;

std::int64_t draw(TestAppWindow& window) {
  using namespace std::chrono;
  const auto start = steady_clock::now();
  window.draw_frame();
  return duration_cast<nanoseconds>(steady_clock::now() - start).count();
}

void report(std::string_view label, Times times) {
  std::ranges::sort(times);
  std::cout << ' ' << label << "_p50_ns=" << times[pairs / 2 - 1]
            << ' ' << label << "_p95_ns=" << times[pairs * 95 / 100 - 1];
}

template<class Scene>
bool measure(std::string_view name, NodeSource source) {
  TestApp control, observed;
  auto a = control.open_window(WindowOptions{}.size(viewport), std::make_unique<Scene>());
  auto b = observed.open_window(WindowOptions{}.size(viewport), std::make_unique<Scene>());
  FrameObserver observer(observed);
  Times off{}, on{}, delta{};
  for (std::size_t i = 0; i < pairs + warmup; ++i) {
    std::int64_t plain, sampled;
    if (i % 2) { plain = draw(a); sampled = draw(b); }
    else { sampled = draw(b); plain = draw(a); }
    const auto frame = observer.latest(b);
    if (!frame || frame->key.present_sequence != i + 1 || frame->nodes.size() != count ||
        frame->nodes.back().source != source || frame->nodes.back().name != "Row") return false;
    if (i < warmup) continue;
    off[i - warmup] = plain;
    on[i - warmup] = sampled;
    delta[i - warmup] = sampled - plain;
  }
  std::cout << name << " nodes=" << count << " warmup=" << warmup << " pairs=" << pairs;
  report("off", off);
  report("on", on);
  report("paired_delta", delta);
  std::cout << '\n';
  return a.render_snapshot().present_count == b.render_snapshot().present_count;
}
} // namespace

int main() {
  return measure<StaticScene>("static", NodeSource::static_node) &&
         measure<WidgetScene>("widget", NodeSource::widget) ? 0 : 1;
}
