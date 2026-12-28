#include "manual_log.hpp"
#include "manual_snapshot.hpp"
#include "../../examples/dock/workspace.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <sstream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  lab::dock::Workspace workspace;
  TestApp app;
  FrameObserver observer(app);
  const auto snapshot = [&] { return dock_test::manual_snapshot(workspace, observer); };
  CHECK(snapshot().contains(R"("windows":[])") && snapshot().contains(R"("records":null)"));
  auto root = app.open_window(WindowOptions{}.size(1152, 660), lab::dock::make_workspace(workspace));
  root.draw_frame();
  const auto first = snapshot();
  CHECK(first.contains(R"("displays":[])") && first.contains(R"("panel_window":1,"undo":false)"));
  CHECK(first.contains(R"("presented":true)") && !first.contains("main.cpp"));
  CHECK(first.contains(R"("platform_capture":)"));
  CHECK(first.contains(R"("display_state":null,"placement":null)"));
  CHECK(snapshot() == first);

  std::ostringstream output;
  dock_test::ManualLog log(output, "vulkan", "wayland", true, false);
  CHECK(!log.finish(0));
  CHECK(log.sample(10, first));
  CHECK(log.sample(11, first));
  CHECK(!log.sample(10, first));
  (void)root.dispatch_platform_event(TextInput{"private-content"});
  root.dispatch_keystroke(KeyboardKey{.key_code = 'F', .modifiers = {.control = true}});
  root.draw_frame();
  CHECK(workspace.windows.size() == 2);
  auto child = app.window(workspace.windows.at(2));
  CHECK(child && child->active());
  observer.exclude_window(workspace.windows.at(dock_main));
  child->simulate_resize({1200, 720}, DpiScale{2});
  child->draw_frame();
  const auto moved = snapshot();
  CHECK(moved.contains(R"("scale":2,)") && moved.contains(R"("panel_window":2,"undo":true)"));
  CHECK(moved.contains(R"("scale":null,)") && moved.contains(R"("presented":false)"));
  CHECK(!moved.contains("private-content") && !moved.contains("int main"));
  CHECK(log.sample(12, moved));
  child->dispatch_keystroke(KeyboardKey{.key_code = 'M', .modifiers = {.control = true}});
  root.draw_frame();
  CHECK(workspace.windows.size() == 1 && !child->active());
  const auto back = snapshot();
  CHECK(back.contains(R"("panel_window":1,"undo":true)"));
  CHECK(log.sample(12, back));
  CHECK(log.finish(14) && !log.finish(15) && !log.sample(15, first));
  const auto text = output.str();
  CHECK(std::ranges::count(text, '\n') == 4);
  CHECK(text.starts_with(R"(dock.manual {"schema":3,"seq":0,"elapsed_ms":10,)"));
  constexpr std::string_view key = R"("run_id":")";
  const auto start = text.find(key);
  CHECK(start != std::string::npos);
  const auto id = text.substr(start + key.size(), 32);
  CHECK(id.size() == 32 && id.find_first_not_of("0123456789abcdef") == std::string::npos);
  const auto field = std::string(key) + id + '"';
  std::istringstream records(text);
  for (std::string line; std::getline(records, line);) CHECK(line.contains(field));
  std::ostringstream separate;
  dock_test::ManualLog next(separate, "vulkan", "wayland", true, false);
  CHECK(next.sample(10, first) && next.finish(14));
  CHECK(separate.str().contains(key) && !separate.str().contains(field));
  CHECK(text.contains(R"("software":true,"mode":"observe","physical":"unverified","phase":"start")"));
  CHECK(text.contains(R"("seq":1,"elapsed_ms":12,)") && text.contains(R"("phase":"change")"));
  CHECK(text.ends_with(R"("phase":"end","snapshot":)" + back + "}\n"));
  output.setstate(std::ios::badbit);
  dock_test::ManualLog broken(output, "dx12", "win32", false, true);
  CHECK(!broken.sample(0, first) && !broken.finish(1));
}
