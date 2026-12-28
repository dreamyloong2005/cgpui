#include "cgpui/prelude.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <array>
#include <memory>
#include <stdexcept>

namespace {
using namespace cgpui;

class CountingChild final : public Element {
 public:
  explicit CountingChild(int& reads) : reads_(reads) {}
  std::string accessibility_name() const override {
    ++reads_;
    return "observed";
  }
 private:
  int& reads_;
};

class Nested final : public View {
 public:
  int reads = 0;
  AnyElement render(ViewContext&) override {
    auto root = std::make_unique<VerticalStackElement>();
    root->set_key(ElementKey{"panel"});
    auto inner = std::make_unique<FlexElement>(FlexDirection::row);
    inner->append_child(button("save").key("save").label("Save").build());
    inner->append_child(std::make_unique<CountingChild>(reads));
    root->append_child(std::move(inner));
    return root;
  }
  void paint(PaintList&, Size) override {}
};

class Static final : public View {
 public:
  bool supports_static_render() const override { return true; }
  StaticElementTreeView render_static(ViewContext& context) override {
    if (title[0] == 'A') FrameObserver::tag(context, {2}, "first");
    nodes[1].text = title;
    return {nodes, children, ElementId{1}};
  }
  void paint(PaintList&, Size) override { title[0] = 'B'; }
  std::string title = "Alpha";
  std::array<StaticElementNode, 2> nodes{
      StaticElementNode{.id = {1}, .children = {0, 1}, .bounds = {{}, {200, 100}}},
      StaticElementNode{.id = {2}, .parent_id = {1}, .kind = StaticElementKind::text,
          .bounds = {{10, 10}, {80, 40}}, .focusable = true}};
  std::array<ElementId, 1> children{ElementId{2}};
};

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
} // namespace

int main() {
  TestApp app;
  auto first = app.open_window(WindowOptions{}.size(200, 100), std::make_unique<Nested>());
  auto second = app.open_window(WindowOptions{}.size(200, 100), std::make_unique<Static>());
  auto* nested = first.root_view_as<Nested>();
  first.draw_frame();
  check(nested->reads == 0, "inactive collector traversed owned children");
  NodeHandle old;
  {
    FrameObserver observer(app);
    check(!observer.latest(first), "unexpected initial frame");
    first.draw_frame();
    auto frame = observer.latest(first);
    check(frame && frame->nodes.size() == 5 && nested->reads == 1, "missing or duplicate owned node");
    check(frame->nodes[2].parent == 1 && !frame->nodes[2].element_id &&
          frame->nodes[2].role == AccessibilityRole::button && frame->nodes[2].bounds &&
          frame->nodes[2].source == NodeSource::owned_child, "bad child");
    check(frame->key_path(2) == std::vector<std::string>{"panel", "save"}, "keys");
    old = {frame->key, 2};
    second.draw_frame();
    auto other = observer.latest(second);
    check(other && other->key.present_sequence == 1 && other->nodes.size() == 2 &&
          other->nodes[1].source == NodeSource::static_node && other->nodes[1].text == "Alpha" &&
          other->nodes[1].key == "first",
          "static source not copied before paint");
    check(observer.hit_test(second, {20, 20}) == ElementId{2}, "static hit");
    second.focus({2});
    second.draw_frame();
    const auto next = observer.latest(second);
    check(next && next->nodes[1].focused && next->nodes[1].text == "Blpha" &&
          next->nodes[1].key.empty() &&
          next->key.present_sequence == 2 && other->nodes[1].text == "Alpha", "borrowed text");
    check(observer.resolve(old) && !observer.resolve({other->key, 1}), "window isolation");
    (void)second.dispatch_platform_event(WindowCloseRequested{});
    check(!observer.latest(second.runtime_id()) && !observer.resolve({next->key, 1}), "close");
    first.simulate_resize({400, 200}, DpiScale{2});
    first.draw_frame();
    check(observer.latest(first)->scale.value == 2 && !observer.resolve(old), "stale after resize");
    old = {observer.latest(first)->key, 2};
  }
  const int previous_reads = nested->reads;
  first.draw_frame();
  check(nested->reads == previous_reads, "detached collector still active");
  for (auto limits : {ObservationLimits{.max_nodes = 2}, ObservationLimits{.max_depth = 1},
                      ObservationLimits{.max_string_bytes = 1}}) {
    FrameObserver limited(app, limits);
    first.draw_frame();
    check(!limited.latest(first) && limited.status(first.runtime_id()) ==
          ObservationStatus::limit_exceeded, "partial sample escaped");
  }
  FrameObserver replacement(app);
  first.draw_frame();
  check(replacement.latest(first) && !replacement.resolve(old), "session collision");
  try {
    FrameObserver duplicate(app);
    return 1;
  } catch (const std::logic_error&) {}
  return 0;
}
