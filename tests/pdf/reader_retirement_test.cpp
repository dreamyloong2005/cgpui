#include "reader_search_fixture.hpp"

#include <iostream>
#include <optional>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace search_fixture;

struct Root final : View {
  void paint(PaintList&, Size) override {}
};

struct Book final : Provider {
  using Provider::Provider;
  PdfResult<void> open(const std::filesystem::path& file, std::stop_token token) override {
    if (file == "blocked") trace->extract(token);
    if (file == "shutdown") {
      // No UI thread can release the gate once it is joining workers.
      std::stop_callback release(token, [&] {
        trace->stopped = true;
        trace->resume.release();
      });
      trace->blocked = true;
      if (!trace->resume.try_acquire_for(5s)) trace->violated = true;
    }
    return Provider::open(file, token);
  }
};

bool until(auto check) {
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  do {
    if (check()) return true;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < deadline);
  return false;
}
} // namespace

int main() {
  std::optional<Reader> reader;
  auto shutdown = std::make_shared<Trace>();
  {
    TestApp app;
    const auto w = app.open_window(WindowOptions{}, std::make_unique<Root>());
    const auto layout = [&] {
      w.window().with_context([&](const auto& cx) { reader->layout({{}, {180, 200}}, cx); });
    };
    const auto stats = [&] {
      RuntimeDiagnosticsSnapshot s;
      w.window().with_context([&](const auto& cx) { s = cx.diagnostics_snapshot(); });
      return s;
    };
    const auto empty = [&] {
      const auto s = stats();
      return !s.task_count && !s.task_group_count && !s.queued_task_count;
    };
    for (std::string_view file : {"blocked", "queued", "search"}) {
      auto trace = std::make_shared<Trace>();
      trace->arm(1);
      reader.emplace(ImageAssetId{900}, [trace] { return std::make_unique<Book>(trace); });
      reader->open(file);
      layout();
      if (file == "search") {
        CHECK(until([&] { app.drain_task_completions(); return reader->status().pages != 0; }));
        layout();
        CHECK(until([&] {
          app.drain_task_completions();
          const auto s = stats();
          return !s.task_count && !s.task_pool_active_work_count;
        }));
        CHECK(reader->find("stale"));
        layout();
      }
      if (file == "queued") CHECK(until([&] { return stats().queued_task_count == 1; }));
      else CHECK(until([&] { return trace->blocked.load(); }));
      CHECK(stats().task_group_count == 2 && stats().task_count == 1);
      reader.reset();
      // Both private groups must disappear without waiting for a provider
      // that ignores its stop request, or draining queued UI callbacks.
      CHECK(empty());
      if (file != "queued") {
        CHECK(trace->stopped && stats().task_pool_active_work_count == 1);
        trace->resume.release();
      }
      CHECK(until([&] { return !stats().task_pool_active_work_count && trace.use_count() == 1; }));
      app.drain_task_completions();
      CHECK(empty() && !trace->violated);
    }
    reader.emplace(ImageAssetId{900}, [shutdown] { return std::make_unique<Book>(shutdown); });
    reader->open("shutdown");
    layout();
    CHECK(until([&] { return shutdown->blocked.load(); }));
  }
  CHECK(shutdown->stopped && !shutdown->violated);
  reader.reset(); // The runtime and its group store are already gone.
  CHECK(shutdown.use_count() == 1);
  return 0;
}
