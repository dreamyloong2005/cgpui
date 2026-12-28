#pragma once

#include "../../examples/ledger_workbench/panels.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Clock = std::chrono::steady_clock;

struct Files {
  std::filesystem::path file = std::filesystem::temp_directory_path() /
      ("ledger-test-" + std::to_string(Clock::now().time_since_epoch().count()));
  std::filesystem::path layout = file.string() + ".layout";
  Files() {
    if (std::filesystem::exists(layout) || !lab::grid::Ledger::create(file, 4096))
      throw std::runtime_error("cannot create private fixture");
  }
  ~Files() {
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    std::filesystem::remove(layout, ignored);
  }
};

struct Fixture {
  lab::workbench::Panels panels;
  lab::dock::Workspace workspace{lab::dock::native_desktop(), &panels};
  TestApp app;

  explicit Fixture(const Files& files) : panels(files.file) { workspace.file = files.layout; }
  TestAppWindow open() {
    WindowOptions options;
    options.size(1200, 700);
    workspace.prepare(options);
    auto w = app.open_window(options, lab::dock::make_workspace(workspace));
    w.draw_frame();
    return w;
  }

  bool settle(const TestAppWindow& w) {
    const auto end = Clock::now() + std::chrono::seconds(5);
    do {
      app.drain_task_completions();
      w.draw_frame();
      const auto& ledger = panels.ledger;
      if (ledger.settled()) return ledger.ready && !ledger.data.pages.failed();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (Clock::now() < end);
    return false;
  }
};

Point center(Rect r) {
  return {r.origin.x + r.size.width / 2, r.origin.y + r.size.height / 2};
}

void click(const TestAppWindow& w, Rect r) {
  w.dispatch_pointer_button(MouseButton::left, true, center(r));
  w.dispatch_pointer_button(MouseButton::left, false, center(r));
  w.draw_frame();
}

void key(const TestAppWindow& w, unsigned code, bool ctrl = false, bool shift = false) {
  w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = ctrl}});
}
} // namespace
