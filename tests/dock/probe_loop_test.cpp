#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_loop.hpp"
#include "../ui/runtime_window_lifecycle_test_support.hpp"

namespace {
using native_probe::Result;

bool check(Result terminal) {
  native_probe::Frames frames;
  int calls = 0, stops = 0;
  const auto finish = [&] {
    ++calls;
    return terminal;
  };
  if (frames.finished_now([&] {
        if (frames.finished_now(finish)) ++stops;
        return Result::pending;
      }) || calls || stops || frames.passed()) return false;
  for (int i = 0; i < 3; ++i)
    if (frames.finished_now(finish)) ++stops;
  if (calls != 1 || stops != 1 || frames.passed() != (terminal == Result::passed)) return false;
#if !defined(__APPLE__)
  // Cocoa's stop/terminate distinction requires a real application loop.
  runtime_window_test::Application app;
  cgpui::AppRunnerOptions options;
  const bool redraw = options.runtime.request_initial_redraw;
  native_probe::configure_probe_loop(options);
  if (options.runtime.request_initial_redraw != redraw || options.setup || app.quits) return false;
  native_probe::stop_platform_probe(app);
  if (app.quits != 1) return false;
#endif
  return true;
}
} // namespace

int main() {
  return check(Result::failed) && check(Result::passed) ? 0 : 1;
}
