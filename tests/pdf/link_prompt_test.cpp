#include "../../examples/pdf/scene.hpp"
#include "reader_search_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace search_fixture;
constexpr auto url = "https://example.invalid/page/1";

struct Annotations final : Provider {
  using Provider::Provider;
  PdfResult<std::vector<PdfLink>> links(std::uint32_t, std::stop_token stop) override {
    Call call(*trace);
    trace->extract(stop);
    return std::vector<PdfLink>{{{{0, 0}, {1, 0.25F}}, url},
                                {{{0, 0.25F}, {1, 0.25F}}, "file:///ignored"},
                                {{{0, 0.50F}, {1, 0.25F}}, url + std::string(800, 'x')}};
  }
};
} // namespace

int main() {
  using namespace search_fixture;
  TestApp app; // TestPlatformApplication records URLs; never launch the operating system handler.
  FrameObserver observer(app);
  auto log = std::make_shared<Trace>();
  auto scene = std::make_unique<lab::pdf::Scene>("a", [log] { return std::make_unique<Annotations>(log); });
  auto& reader = scene->reader;
  auto win = app.open_window(WindowOptions{}.size(960, 620), std::move(scene));
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    if (!frame) return NodeSample{};
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto until = [&](auto check) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      app.run_until_parked();
      if (check()) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto key = [&](unsigned code) {
    win.dispatch_keystroke({.key_code = code});
    win.draw_frame();
  };
  const auto click = [&](Point p) {
    win.dispatch_pointer_button(MouseButton::left, true, p);
    win.dispatch_pointer_button(MouseButton::left, false, p);
    win.draw_frame();
  };
  const auto calls = [&] { return app.platform_service_snapshot().open_url_count; };
  const auto status = [&] { return node("PDF link status").value; };
  const auto closed = [&] {
    return status().empty() && !node("Open link").bounds && !node("PDF link URL").bounds &&
           reader.status().links.phase == LinkPhase::idle && reader.pending_link().empty();
  };
  const auto inspect = [&](float y) {
    key('L');
    const auto [p, size] = reader.status().page_bounds;
    click({p.x + size.width / 2, p.y + size.height * y});
  };
  const auto prompt = [&] {
    inspect(0.1F);
    return until([&] { return node("PDF link URL").value == url && node("Open link").bounds; });
  };
  win.draw_frame();
  CHECK(until([&] { return reader.status().ready; }) && closed());
  key(114);
  key('L');
  CHECK(closed() && node("PDF find").bounds);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "old"}));
  key(27);
  key(27);
  key('L');
  CHECK(win.dispatch_platform_event(TextInput{.text = "old", .composed = true}));
  key(27);
  key(114);
  CHECK(win.dispatch_platform_event(TextInput{.text = "新", .composed = true}));
  CHECK(node("PDF find").value == "新");
  key(27);
  log->arm(1);
  inspect(0.1F);
  CHECK(until([&] { return log->blocked.load(); }));
  key('O');
  CHECK(!calls() && !node("Open link").bounds);
  key(27);
  CHECK(log->stopped && closed());
  log->resume.release();
  CHECK(prompt() && !calls());
  key(13); // Enter, auto-repeat, modified O, selection click release and page keys cannot consent.
  key(34);
  key('B');
  key(114);
  CHECK(win.dispatch_platform_event(KeyboardKey{.key_code = 'O', .repeated = true}));
  CHECK(win.dispatch_platform_event(KeyboardKey{.key_code = 'O', .modifiers = {.control = true}}));
  CHECK(!calls() && !reader.status().page && !node("PDF outline").bounds && !node("PDF find").bounds);
  const auto button = node("Open link").bounds;
  CHECK(button);
  const Point at{button->origin.x + 25, button->origin.y + 10};
  win.dispatch_pointer_button(MouseButton::left, false, at);
  win.dispatch_pointer_button(MouseButton::left, true, at);
  win.dispatch_pointer_button(MouseButton::left, false, {0, 0});
  CHECK(!calls());
  win.dispatch_window_focus(false);
  win.draw_frame();
  CHECK(closed());
  win.dispatch_window_focus(true);
  for (const auto y : {0.37F, 0.61F, 0.88F}) {
    inspect(y);
    CHECK(until([&] { return reader.status().links.phase != LinkPhase::checking; }));
    CHECK(!status().empty() && !node("Open link").bounds && !node("PDF link URL").bounds);
    key('O');
    CHECK(!calls() && !closed());
    const auto cancel = node("Cancel").bounds;
    CHECK(cancel);
    click({cancel->origin.x + 12, cancel->origin.y + 12});
    CHECK(closed());
  }
  CHECK(prompt());
  reader.open("b");
  key('O');
  CHECK(until([&] { return reader.status().ready; }) && closed() && !calls());
  CHECK(prompt());
  key('O');
  key('O');
  CHECK(calls() == 1 && app.opened_url() == url && closed());
  CHECK(prompt());
  click(at);
  CHECK(closed() && calls() == 2 && app.opened_url() == url && !log->violated);
  return 0;
}
