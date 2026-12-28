#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& name) {
  std::ifstream stream(std::filesystem::path(CGPUI_SOURCE_ROOT) / name);
  if (!stream) throw std::runtime_error("Missing: " + name);
  return {std::istreambuf_iterator<char>(stream), {}};
}

void check(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}
} // namespace

int main() {
  try {
    for (const auto* file : {"node", "frame", "observer", "capture", "grid", "flex"}) {
      auto header = read("include/cgpui/ui/observation/" + std::string(file) + ".hpp");
      check(!header.contains("src/ui/") && !header.contains("cgpui/testing/"), file);
    }
    for (const auto* file : {"observer", "frame_sample", "collector", "dynamic_tree", "static_tree",
                             "owned_children", "test_app", "tag", "capture_attempt",
                             "capture_ticket", "hit_test", "grid_trace", "flex_trace", "placement_trace"}) {
      auto source = read("src/ui/observation/" + std::string(file) + ".cpp");
      check(!source.contains("set_after_") && !source.contains("cgpui/testing/"), file);
    }
    for (const auto* file : {"runtime_renderer_frame_results.cpp", "runtime_window_frame_results.cpp"}) {
      const auto code = read("src/ui/" + std::string(file));
      const auto begin = code.find("sink->begin(");
      const auto stage = code.find("sample->stage(");
      const auto draw = code.find("render_view(");
      const auto publish = code.find("sample->publish(");
      const auto callback = code.find("after_frame_callback_");
      check(begin < stage && stage < draw && draw < publish && publish < callback &&
            callback != std::string::npos, file);
      check(!code.contains("NodeCollector") && !code.contains("NodeSample") &&
            !code.contains("dynamic_cast<") && !code.contains("last_frame_pixels"), file);
    }
    check(read("packages/ui/mcpp.toml").contains("src/ui/observation/*.cpp"), "ui source glob");
    const auto render = read("src/ui/render_view.cpp");
    const auto present = render.find("(*frame)->present()");
    check(render.find("sample->before_present") < present &&
          present < render.find("sample->after_present") &&
          render.contains("if (sample && result)") && !render.contains("last_frame_pixels"),
          "only successful presentation can complete a capture");
    const auto capture = read("src/ui/observation/capture_attempt.cpp");
    check(capture.contains("request_pixel_capture") && capture.contains("last_frame_pixels"),
          "capture belongs to an individual attempt");
    check(read("packages/devtools/mcpp.toml").contains("src/devtools/inspect/*.cpp"), "tool glob");
    for (const auto* name : {"preview", "selection"}) {
      const auto source = read("src/devtools/inspect/" + std::string(name) + ".cpp");
      check(!source.contains("../ui/") && !source.contains("dispatch_"), name);
      check(!read("include/cgpui/devtools/" + std::string(name) + ".hpp").contains("src/"), name);
    }
    check(read("examples/inspector/session.cpp").contains("exclude_window("), "no self inspection");
    check(read("packages/devtools/mcpp.toml").contains("src/devtools/reload/*.cpp"), "reload glob");
    for (const auto* name : {"live_config", "live_file", "live_layout", "live_controls"}) {
      const auto header = read("include/cgpui/devtools/" + std::string(name) + ".hpp");
      check(!header.contains("src/") && !header.contains("jthread") && !header.contains("mutex"),
            "reload implementation leaked into public header");
    }
    for (const auto* name : {"live_config", "json_cursor", "live_layout", "live_controls", "live_file", "reload_buffer"}) {
      const auto source = read("src/devtools/reload/" + std::string(name) + ".cpp");
      check(!source.contains("WindowRuntime") && !source.contains("set_app_theme") &&
            !source.contains("examples/") && !source.contains("directory_iterator"), name);
    }
    const auto binding = read("examples/inspector/live_progress.cpp");
    check(binding.contains("set_app_theme(") && !binding.contains("set_window_theme(") &&
          !binding.contains("set_percent("), "reload preserves view state and window theme");
    const auto layout = read("src/devtools/reload/live_layout.cpp");
    const auto schema = read("include/cgpui/devtools/live_layout.hpp");
    check(schema.contains("struct LayoutField") && schema.contains("struct LayoutOverride") &&
          !schema.contains("cgpui/ui") && !schema.contains("JsonCursor") &&
          layout.contains("JsonCursor") && layout.contains("rule.actions") &&
          !layout.contains("demo/") && !layout.contains("filesystem") &&
          read("src/devtools/reload/live_config.cpp").contains("detail::parse_live_layout("),
          "fixed-depth, scene-independent opt-in layout grammar");
    check(binding.contains("fine-adjust") && binding.contains("demo/hint") &&
          binding.find("prepare_progress(") < binding.find("view->set_layout(") &&
          binding.find("view->set_layout(") < binding.find("runtime.set_app_theme("),
          "commit layout only after candidate preparation and before synchronous redraw");
    const auto live_tests = read("tests/devtools/mcpp.toml");
    check(live_tests.contains("live_progress_layout_test.cpp") && live_tests.contains("live_layout_test.cpp"),
          "layout parser and scene coverage");
    const auto controls = read("src/devtools/reload/live_controls.cpp");
    check(controls.contains("validate_live_controls(") && controls.contains("parse_live_controls(") &&
          !controls.contains("demo/") && !controls.contains("filesystem") &&
          !read("include/cgpui/devtools/live_controls.hpp").contains("cgpui/ui") &&
          binding.contains("demo/controls") && live_tests.contains("live_controls_test.cpp") &&
          live_tests.contains("live_progress_controls_test.cpp"), "opt-in controls parser and scene");
    for (const auto* name : {"progress.cpp", "progress.hpp", "progress_paint.cpp", "progress_layout.cpp",
                             "progress_input.cpp", "progress_number.cpp"}) {
      const auto scene = read("examples/component_lab/" + std::string(name));
      check(!scene.contains("devtools") && !scene.contains("LiveFile"), name);
    }
    check(read("packages/ui-testing/mcpp.toml").contains("src/testing/*.cpp"), "test source glob");
    const auto scroll = read("src/testing/driver_scroll.cpp");
    const auto tests = read("tests/ui-testing/mcpp.toml");
    check(scroll.contains("Driver::scroll_to(") && scroll.contains("PointerScrolled") &&
          scroll.contains("last_event(") && scroll.contains("hit_test(") && !scroll.contains("../ui/") &&
          !scroll.contains("tree_view") && !scroll.contains("sleep") &&
          !read("include/cgpui/testing/driver.hpp").contains("PointerScrolled") &&
          tests.contains("driver_scroll_tree_test.cpp") && tests.contains("driver_scroll_safety_test.cpp"),
          "virtual navigation uses a separate public-event driver, not widget internals");
    check(!read("src/testing/driver_action.cpp").contains("../ui/"), "semantic events use public API");
    check(!read("include/cgpui/ui/widget_tree.hpp").contains("optional<ElementKey>"),
          "frame tags must not add storage to every workbench widget");
    check(!read("src/ui/observation/tag.cpp").contains("FrameObserver::State"),
          "tagging must not require the concrete collector");
    for (const auto* file : {"packages/ui/mcpp.toml", "packages/app/mcpp.toml",
                             "examples/component_lab/mcpp.toml", "include/cgpui/prelude.hpp",
                             "include/cgpui/ui/ui.hpp"}) {
      const auto text = read(file);
      check(!text.contains("ui-testing") && !text.contains("devtools") && !text.contains("cgpui/testing/") &&
            !text.contains("cgpui/ui/observation/"), file);
    }
    for (const auto* name : {"locator", "driver"}) {
      check(!read("src/testing/" + std::string(name) + ".cpp").contains("../ui/"), name);
      check(!read("include/cgpui/testing/" + std::string(name) + ".hpp").contains("src/"), name);
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
  return 0;
}
