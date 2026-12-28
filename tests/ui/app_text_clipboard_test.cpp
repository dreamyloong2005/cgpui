#include "cgpui/app/text_clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <iostream>
#include <memory>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
struct Empty final : cgpui::View {
  void paint(cgpui::PaintList&, cgpui::Size) override {}
};
} // namespace

int main() {
  using namespace cgpui;
  MemoryClipboard override;
  AppRunnerOptions options;
  AppRunnerOptions unavailable;
  AppRunnerOptions prior;
  TestApp app;
  auto window = app.open_window(WindowOptions{}, std::make_unique<Empty>());
  auto other = app.open_window(WindowOptions{}, std::make_unique<Empty>());
  int created = 0, setups = 0;
  MemoryClipboard* service = nullptr;
  bool rejected = false;
  const auto install = [&](const AppRunnerOptions& settings) {
    window.window().with_context([&](const WindowRuntimeContext& cx) { settings.setup(cx.runtime); });
  };
  options.setup = [&](WindowRuntime&) { ++setups; };
  enable_text_clipboard(options, [&] {
    ++created;
    rejected = !app.write_to_clipboard("reentrant");
    auto result = std::make_unique<MemoryClipboard>();
    service = result.get();
    return result;
  });
  install(options);
  CHECK(!created && setups == 1);
  CHECK(!app.write_to_clipboard(std::string_view("a\0b", 3)) && !app.write_to_clipboard("\xff") && !created);
  CHECK(app.write_to_clipboard("海🌊") && rejected && created == 1);
  CHECK(service && service->read_text() == "海🌊");
  CHECK(!app.write_to_clipboard(std::string_view("a\0b", 3)) && service->read_text() == "海🌊");
  CHECK(service->write_text("\xc0\x80") && !app.read_from_clipboard());
  CHECK(service->write_text("peer\ntext"));
  bool received = false;
  other.window().with_context([&](const WindowRuntimeContext& cx) {
    received = cx.runtime.read_clipboard_text() == "peer\ntext";
  });
  CHECK(received && created == 1);
  prior = options;
  options = {};
  CHECK(app.read_from_clipboard() == "peer\ntext" && created == 1);
  int calls = 0;
  enable_text_clipboard(unavailable, [&] { ++calls; return std::unique_ptr<Clipboard>{}; });
  install(unavailable);
  CHECK(!app.read_from_clipboard() && !app.write_to_clipboard("no") && calls == 1);
  options.setup = [&](WindowRuntime& runtime) { runtime.set_clipboard(&override); };
  enable_text_clipboard(options, [&] { ++calls; return std::unique_ptr<Clipboard>{}; });
  install(options);
  CHECK(app.write_to_clipboard("override") && override.read_text() == "override" && calls == 1);
  return 0;
}
