#include "../ui/window_runtime_test_support.hpp"

#include "cgpui/devtools/inspection.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <stdexcept>

namespace {
using namespace cgpui;
using namespace cgpui::devtools;
using namespace std::chrono_literals;

void check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

// Exercise both confirmation and reads against an otherwise identical frame key.
struct Grants {
  InspectionSession pending{true}, active{true};
  InspectionRequest request;

  void start(const FrameObserver& observer, WindowRuntimeId id) {
    request = {id, InspectionScope::statistics, 60s};
    check(pending.request(observer, request) && active.request(observer, request) &&
          active.approve(observer, request) && active.read(observer), "grant setup");
  }

  void reject(const FrameObserver& observer) {
    check(!pending.approve(observer, request) && pending.status() == InspectionStatus::invalidated,
          "confirmation transferred across identity");
    check(!active.read(observer) && active.status() == InspectionStatus::invalidated,
          "read transferred across identity");
  }
};

void different_observer() {
  TestApp a, b;
  FrameObserver first(a), second(b);
  auto target = a.open_window({}, std::make_unique<RegistryView>());
  auto foreign = b.open_window({}, std::make_unique<RegistryView>());
  target.draw_frame();
  foreign.draw_frame();
  const auto original = first.latest(target), replacement = second.latest(foreign);
  check(original && replacement && original->key.window == replacement->key.window &&
        original->key.generation == replacement->key.generation &&
        original->key.present_sequence == replacement->key.present_sequence &&
        original->key.session != replacement->key.session, "observer collision fixture");
  Grants grants;
  grants.start(first, target.runtime_id());
  grants.reject(second);
  grants.reject(first); // Returning to the real observer must not restore the grant.
}

void rebuilt_window() {
  RuntimeFixture fixture;
  WindowRuntime runtime(fixture.app, fixture.view, [&](const RenderSurfaceDescriptor&) {
    return Result<Renderer*>{&fixture.renderer};
  });
  FrameObserver observer(runtime);
  const auto id = runtime.root_window_runtime_id();
  Grants grants;
  FrameKey original;
  int frames = 0;
  runtime.set_after_frame_callback([&](const ViewContext&) {
    const auto frame = observer.latest(id);
    check(frame != nullptr, "missing presented frame");
    if (++frames == 1) {
      original = frame->key;
      grants.start(observer, id);
    } else {
      check(frame->key.session == original.session && frame->key.window == original.window &&
            frame->key.present_sequence == original.present_sequence &&
            frame->key.generation != original.generation, "window collision fixture");
      grants.reject(observer);
    }
  });
  check(runtime.run({}) == 0 && frames == 1 && !observer.latest(id), "root teardown");
  // Do not poll during teardown: generation must reject a ready, newly presented frame.
  check(runtime.run({}) == 0 && frames == 2, "root rebuild");
}
} // namespace

int main() {
  different_observer();
  rebuilt_window();
}
