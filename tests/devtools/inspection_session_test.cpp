#include "cgpui/devtools/inspection.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <chrono>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {
using namespace cgpui;
using namespace cgpui::devtools;
using namespace std::chrono_literals;
using Scope = InspectionScope;
using Status = InspectionStatus;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

class Scene final : public View {
 public:
  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    const auto panel = tree.add(tree.root(), WidgetNode{.name = "Private panel"});
    tree.add(panel, WidgetNode{.role = AccessibilityRole::slider, .name = "Private value",
        .value = "42", .bounds = {{8, 8}, {20, 20}}});
    tree.install(cx);
    return {};
  }
  void paint(PaintList& list, Size size) override {
    list.fill_rect({{}, size}, {1, 0, 0, 1});
  }
};

void permissions(const FrameObserver& observer, InspectionRequest request, WindowRuntimeId other) {
  const auto id = request.window;
  InspectionSession disabled;
  check(!disabled.request(observer, request) && !disabled.approve(observer, request) &&
        !disabled.read(observer) && disabled.status() == Status::disabled, "disabled by default");
  InspectionSession session(true);
  for (const auto& bad : {InspectionRequest{{}, Scope::statistics, 1s},
                          InspectionRequest{id, static_cast<Scope>(99), 1s},
                          InspectionRequest{id, Scope::statistics, -1ms},
                          InspectionRequest{id, Scope::statistics, 0ms},
                          InspectionRequest{id, Scope::statistics, 60001ms}})
    check(!session.request(observer, bad) && session.status() == Status::idle, "invalid request");
  check(!session.approve(observer, request) && session.request(observer, request) &&
        !session.read(observer) && session.status() == Status::pending, "approval required");
  session.deny();
  check(!session.approve(observer, request) && !session.read(observer) &&
        session.status() == Status::denied, "denial ignored");
  InspectionSession closed(true);
  closed.disconnect();
  check(!closed.request(observer, request) && closed.status() == Status::disconnected,
        "request after disconnect");
  for (auto stop : {Status::disconnected, Status::revoked}) {
    InspectionSession pending(true);
    check(pending.request(observer, request), "pending request");
    if (stop == Status::disconnected) pending.disconnect();
    else pending.revoke();
    check(!pending.approve(observer, request) && !pending.read(observer) &&
          !pending.request(observer, request) && pending.status() == stop, "late approval");
  }
  for (const auto& changed : {InspectionRequest{other, request.scope, request.duration},
                              InspectionRequest{id, Scope::tree_and_statistics, request.duration},
                              InspectionRequest{id, request.scope, request.duration - 1ms}}) {
    InspectionSession pending(true);
    check(pending.request(observer, request) && !pending.request(observer, changed) &&
          !pending.approve(observer, changed) && pending.status() == Status::denied &&
          !pending.approve(observer, request) && !pending.read(observer), "confirmation mismatch");
  }
}

void expiry(const FrameObserver& observer, WindowRuntimeId id) {
  InspectionSession pending(true), active(true);
  const InspectionRequest first{id, Scope::statistics, 1ms}, second{id, Scope::statistics, 100ms};
  check(pending.request(observer, first) && active.request(observer, second) &&
        active.approve(observer, second), "valid deadline");
  std::this_thread::sleep_for(110ms);
  check(!pending.approve(observer, first) && pending.status() == Status::expired,
        "confirmation extended expired request");
  check(!active.read(observer) && active.status() == Status::expired, "idle grant did not expire");
}

void projection(const FrameObserver& observer, const TestAppWindow& window) {
  InspectionSession stats(true), tree(true);
  const InspectionRequest limited{window.runtime_id(), Scope::statistics, 60000ms};
  const InspectionRequest full{window.runtime_id(), Scope::tree_and_statistics, 60000ms};
  check(stats.request(observer, limited) && stats.approve(observer, limited) &&
        !stats.request(observer, full) && stats.status() == Status::active, "grant replaced");
  check(tree.request(observer, full) && tree.approve(observer, full), "tree approval");
  for (int i = 0; i < 2; ++i) {
    if (i) window.draw_frame();
    const auto frame = observer.latest(window);
    check(frame && frame->nodes.size() == 3 && frame->nodes[2].parent == 1 &&
          frame->nodes[2].role == AccessibilityRole::slider && frame->statistics.paint_command_count,
          "missing test data");
    const auto counts = stats.read(observer), rows = tree.read(observer);
    check(counts && counts->nodes.empty() && rows && rows->nodes.size() == frame->nodes.size(),
          "incorrect scope");
    for (const auto* result : {&*counts, &*rows})
      check(result->frame == frame->key.present_sequence &&
            result->paint_commands == frame->statistics.paint_command_count &&
            result->submitted_commands == frame->statistics.submitted_command_count, "stale counts");
    for (std::size_t n = 0; n < rows->nodes.size(); ++n)
      check(rows->nodes[n].role == frame->nodes[n].role &&
            rows->nodes[n].parent == frame->nodes[n].parent, "wrong tree projection");
  }
  stats.disconnect();
  tree.revoke();
  window.draw_frame();
  check(!stats.read(observer) && !stats.request(observer, limited) && !stats.approve(observer, limited) &&
        stats.status() == Status::disconnected, "disconnected session reused");
  check(!tree.read(observer) && !tree.approve(observer, full) && tree.status() == Status::revoked,
        "revoked grant reused");
}
} // namespace

int main() {
  TestApp app;
  auto target = app.open_window({}, std::make_unique<Scene>());
  auto other = app.open_window({}, std::make_unique<Scene>());
  FrameObserver observer(app);
  const InspectionRequest request{target.runtime_id(), Scope::statistics, 60000ms};
  InspectionSession session(true);
  check(!session.request(observer, request) && session.status() == Status::idle, "no frame");
  target.draw_frame();
  other.draw_frame();
  permissions(observer, request, other.runtime_id());
  expiry(observer, request.window);
  projection(observer, target);
  check(session.request(observer, request) && session.approve(observer, request), "target approval");
  target.simulate_resize({320, 200}, {2});
  check(!session.read(observer) && session.status() == Status::invalidated, "retained stale frame");
  target.draw_frame();
  check(observer.latest(target) && !session.read(observer) && !session.approve(observer, request),
        "redraw revived grant");
  InspectionSession closing(true);
  check(closing.request(observer, request) && closing.approve(observer, request), "new session");
  (void)target.dispatch_platform_event(WindowCloseRequested{});
  check(observer.latest(other) && !closing.read(observer) && closing.status() == Status::invalidated,
        "closed target replaced by other window");
}
