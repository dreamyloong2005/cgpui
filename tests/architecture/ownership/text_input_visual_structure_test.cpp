#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using Keys = std::initializer_list<const char*>;
void check(const std::string& path, int limit, Keys required, Keys forbidden = {}) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  const std::string text{std::istreambuf_iterator<char>(input), {}};
  if (text.empty() || std::ranges::count(text, '\n') + !text.ends_with('\n') > limit)
    throw std::runtime_error(path + " missing or oversized");
  for (auto key : required)
    if (!text.contains(key)) throw std::runtime_error(path + " missing " + key);
  for (auto key : forbidden)
    if (text.contains(key)) throw std::runtime_error(path + " must not contain " + key);
}
} // namespace

int main() try {
  const auto logical = {"text_visual_", "measure_text(", "TextWrapLayout"};
  check("include/cgpui/ui/text_model.hpp", 224, {"caret_affinity() const;", "TextCaretAffinity affinity);"}, logical);
  check("src/ui/text_model_selection.cpp", 130, {"TextModel::caret_affinity(", "caret_affinity_.reset()"}, logical);
  check("src/ui/text_model_navigation.cpp", 260, {"TextModel::move_cursor_next("}, logical);
  check("src/ui/text_input_visual_internal.hpp", 30, {"VisualInputResult", "move_text_input("}, {"WindowRuntime"});
  check("src/ui/text_input_visual.cpp", 110, {"text_visual_step(", "text_visual_selection_edge(",
        "wrap_text_measurement(", "model.has_composition()"}, {"WindowRuntime", "visit_visual_columns", "src/renderer/"});
  check("src/ui/runtime_event_keyboard.cpp", 70, {"dispatch_key_binding_for_event(", "handle_text_key(",
        "move_text_input("}, logical);
  check("src/ui/runtime_text_pointer_selection.cpp", 100, {"hit->affinity", "record->scale"}, {"text_visual_step("});
  check("src/ui/runtime_window_text.cpp", 100, {"handle_text_key(", "record.scale", "apply_record_ime_placement(",
        "apply_text_pointer_selection("}, {"state_->input.", "state_->windows.scale_", "text_visual_step("});
  check("src/ui/runtime_context_text.cpp", 75, {"text_model_for_window(", "text_ime_rect_for_window(",
        "copy_text_for_window(", "cut_text_for_window(", "paste_text_for_window("}, {"runtime.focused_text_model()"});
  check("src/ui/workbench/keyed_widget_input.cpp", 135, {"window_element_hosts_", "models.erase(", "text_drag"});
  check("src/ui/runtime_clipboard.cpp", 220, {"ClipboardTarget", "text_model_for_window(", "clipboard_busy_"},
        {"focused_text_model()"});
  check("src/ui/text_selection_paint_geometry.cpp", 165, {"text_visual_location(", "text_visual_ranges("});
  for (auto name : {"element_text_geometry", "element_text_paint"})
    check("src/ui/" + std::string(name) + ".cpp", 110, {"model_->caret_affinity()"}, logical);
  check("tests/ui/mcpp.toml", 220, {"text_input_visual_test.cpp", "text_input_window_visual_test.cpp",
        "text_input_key_priority_test.cpp", "text_model_affinity_test.cpp",
        "text_window_binding_lifetime_test.cpp", "text_clipboard_reentrant_test.cpp"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
