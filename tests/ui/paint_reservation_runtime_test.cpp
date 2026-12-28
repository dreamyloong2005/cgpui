#include "runtime_frame_readiness_test_support.hpp"
#include "paint_reservation_internal.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using Target = std::shared_ptr<readiness_test::State>;
constexpr std::size_t unit = sizeof(PaintCommand);

struct Probe final : View {
  std::size_t count = 0, initial_capacity = 0, paints = 0;
  bool valid = true;

  void paint(PaintList& list, Size) override {
    ++paints;
    valid &= list.commands().empty();
    initial_capacity = RuntimePaintReservation::capacity(list);
    for (std::size_t i = 0; i < count; ++i) {
      list.fill_rect({{float(i), 1}, {3, 4}}, {.a = .75F});
    }
    valid &= list.commands().size() == count;
  }
};

// Exercise both actual runtime event paths without an observer or a GPU.
struct Session {
  readiness_test::Application app;
  Probe root;
  Probe* child = nullptr;
  std::vector<std::unique_ptr<readiness_test::Renderer>> renderers;
  WindowRuntime runtime{app, root, [this](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<readiness_test::Renderer>(app.last_created));
    return renderers.back().get();
  }};

  void configure(std::size_t bytes) { RuntimePaintReservation::configure(runtime, bytes); }

  bool run(const auto& script) {
    bool ok = false;
    app.on_run = [&] { ok = script(); };
    const auto status = runtime.run({}, {.request_initial_redraw = false});
    app.on_run = {};
    return !status && ok;
  }

  // Check capacity before the first append, including shrinking and empty frames.
  bool draw(const Target& target, Probe& view, std::size_t count, std::size_t expected) {
    view.count = count;
    const auto before = view.paints;
    const auto presents = target->presents;
    app.emit(target, WindowRedrawRequested{});
    if (!view.valid || view.paints != before + 1 || target->presents != presents + 1) return false;
    // reserve(n) can give a capacity greater than n. Compare to a fresh
    // explicit reservation on the same standard library.
    PaintList reference;
    if (expected && !RuntimePaintReservation::apply(reference, expected)) return false;
    if (view.initial_capacity == RuntimePaintReservation::capacity(reference)) return true;
    std::cerr << "paint reservation: count=" << count << " expected=" << expected
              << " initial_capacity=" << view.initial_capacity << '\n';
    return false;
  }

  bool retries(const Target& target, Probe& view, std::size_t previous) {
    const auto paints = view.paints;
    const auto presents = target->presents;
    const auto begins = target->begins;
    target->outcomes = {ErrorCode::frame_not_ready};
    app.emit(target, WindowRedrawRequested{});
    if (view.paints != paints || target->presents != presents || target->begins != begins + 1)
      return false;
    if (!draw(target, view, previous, previous)) return false;
    target->present_error = ErrorCode::renderer_recovery_pending;
    const bool failed = draw(target, view, 4, previous);
    target->present_error.reset();
    return failed && draw(target, view, previous, previous);
  }

  bool windows() {
    auto other = std::make_unique<Probe>();
    child = other.get();
    if (!runtime.try_open_window(WindowOptions{}.size(100, 100), std::move(other))) return false;
    const auto a = app.root, b = app.last_created;
    if (!a || !b || a == b) return false;
    if (!draw(a, root, 96, 0) || !draw(b, *child, 24, 0) ||
        !draw(a, root, 96, 96) || !draw(b, *child, 48, 24)) return false;
    if (!retries(a, root, 96) || !retries(b, *child, 48)) return false;

    // A small successful frame replaces the old hint, not a high-water mark.
    if (!draw(a, root, 8, 96) || !draw(a, root, 96, 8) ||
        !draw(a, root, 0, 96) || !draw(a, root, 96, 0)) return false;
    b->on_present = [&] { configure(33 * unit - 1); };
    if (!draw(b, *child, 48, 48) || !draw(b, *child, 48, 0) ||
        !draw(a, root, 96, 0) || !draw(b, *child, 48, 32) ||
        !draw(a, root, 96, 32)) return false;

    return true;
  }

  bool restarted() {
    const auto a = app.root, b = app.last_created;
    if (!b || b == a || !draw(a, root, 96, 0) || !draw(b, *child, 48, 0) ||
        !draw(a, root, 96, 32) || !draw(b, *child, 48, 32)) return false;
    configure(0);
    return draw(a, root, 96, 0) && draw(b, *child, 48, 0) && draw(b, *child, 48, 0);
  }
};
} // namespace

int main() {
  Session s;
  const auto root_draw = [&](std::size_t n, std::size_t expected) {
    return s.draw(s.app.root, s.root, n, expected);
  };
  if (!s.run([&] { return root_draw(64, 0) && root_draw(64, 0); })) return 1;
  s.configure(128 * unit);
  for (int run = 0; run < 2; ++run) {
    if (!s.run([&] { return root_draw(64, 0) && root_draw(64, 64); })) return 2;
  }
  if (!s.run([&] { return s.windows(); }) || !s.run([&] { return s.restarted(); })) return 3;
  s.configure(~std::size_t{0});
  constexpr auto limit = (2U * 1024 * 1024) / unit;
  if (!s.run([&] { return root_draw(limit + 1, 0) && root_draw(limit + 1, limit); })) return 4;
  return 0;
}
