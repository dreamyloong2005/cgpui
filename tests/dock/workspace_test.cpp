#include "../../examples/dock/workspace.hpp"
#include "cgpui/dock/persistence.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
namespace fs = std::filesystem;

struct TempLayout {
  fs::path file = fs::temp_directory_path() /
      ("dock-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".layout");

  ~TempLayout() {
    std::error_code ignored;
    fs::remove(file, ignored);
  }
};

void ctrl(const TestAppWindow& w, unsigned code, bool shift = false) {
  w.dispatch_keystroke(KeyboardKey{.key_code = code, .modifiers = {.shift = shift, .control = true}});
  w.draw_frame();
}

} // namespace

int main() {
  TempLayout temp;
  std::string saved;
  {
    lab::dock::Workspace workspace;
    workspace.file = temp.file;
    TestApp app;
    FrameObserver observer(app);
    auto main = app.open_window(WindowOptions{}.size(1152, 660), lab::dock::make_workspace(workspace));
    main.draw_frame();
    const auto& layout = workspace.session.layout();
    const auto frame = observer.latest(main);
    CHECK(frame && std::ranges::count(frame->nodes, AccessibilityRole::tab, &NodeSample::role) == 6);
    CHECK(std::ranges::count(frame->nodes, AccessibilityRole::tab_list, &NodeSample::role) == 3);
    const auto original = std::string(workspace.documents.at(3).text());
    (void)main.dispatch_platform_event(TextInput{"!"});
    CHECK(workspace.documents.at(3).text() == original + "!");
    app.simulate_prompt_answer(NativeMessageDialogResponse::no);
    ctrl(main, 'W');
    CHECK(layout.group_of(3) == 2 && app.platform_service_snapshot().message_dialog_count == 1);

    ctrl(main, '1', true);
    ctrl(main, 'F');
    CHECK(workspace.windows.size() == 2 && layout.window_of(layout.group_of(3)) == 2);
    auto floating = app.window(workspace.windows.at(2));
    CHECK(floating && floating->active());
    floating->simulate_resize({1200, 720}, DpiScale{2});
    floating->draw_frame();
    auto sample = observer.latest(*floating);
    CHECK(sample && sample->scale.value == 2 && sample->viewport.width == 600);
    CHECK(std::ranges::count(sample->nodes, AccessibilityRole::tab, &NodeSample::role) == 1);
    ctrl(main, 'S');
    CHECK(workspace.status == "Layout saved");
    ctrl(main, 'S');
    CHECK(workspace.status == "Layout saved");
    saved = encode_dock_layout(workspace.snapshot());
    floating->dispatch_keystroke(KeyboardKey{.key_code = 'M', .modifiers = {.control = true}});
    main.draw_frame();
    CHECK(workspace.windows.size() == 1 && !floating->active());
    CHECK(layout.window_of(layout.group_of(3)) == dock_main);
    ctrl(main, 'Z');
    CHECK(workspace.documents.at(3).text() == original);
    ctrl(main, '1');
    CHECK(layout.group_of(3) == 2 && layout.tabs(2)->active == 3);
    ctrl(main, 'O');
    CHECK(layout.windows.size() == 2);
  }
  {
    lab::dock::Workspace workspace;
    workspace.file = temp.file;
    WindowOptions options;
    workspace.prepare(options);
    TestApp app;
    auto main = app.open_window(options, lab::dock::make_workspace(workspace));
    main.draw_frame();
    CHECK(workspace.windows.size() == 2);
    CHECK(encode_dock_layout(workspace.session.layout()) == saved);
    ctrl(main, '0');
    CHECK(workspace.session.layout().nodes.size() == 5 && workspace.windows.size() == 1);
    std::ofstream(temp.file) << "broken";
    const auto before = encode_dock_layout(workspace.session.layout());
    ctrl(main, 'O');
    CHECK(encode_dock_layout(workspace.session.layout()) == before);
    ctrl(main, 'S');
    CHECK(workspace.status == "Cannot save layout");
  }
}
