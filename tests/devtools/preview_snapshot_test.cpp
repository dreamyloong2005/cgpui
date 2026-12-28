#include "../../examples/inspector/preview_host.hpp"
#include "../../examples/inspector/preview_controls.hpp"

#include <limits>
#include <utility>

namespace {
using namespace cgpui;

int controls(FrameSample frame) {
  auto slider = frame.nodes[2];
  frame.nodes[2] = NodeSample{.parent = 0, .element_id = ElementId{3}, .key = "demo/controls",
                              .bounds = Rect{{}, {220, 24}}};
  if (inspector::progress_percent(frame) != 25 ||
      !inspector::progress_fields(frame, 25).contains("children=-")) return 8;
  slider.parent = 2;
  slider.focused = true;
  frame.nodes.push_back(slider);
  const auto single = inspector::progress_controls(frame);
  if (!single || single->number || !single->slider) return 9;
  frame.nodes.push_back(NodeSample{.parent = 2, .element_id = ElementId{8}, .key = "demo/value",
      .role = AccessibilityRole::text_input, .name = "private-name", .text = "private-preedit",
      .value = "private-value", .bounds = Rect{{150, 0}, {50, 24}}, .focusable = true});
  auto& first = frame.nodes[3];
  auto& second = frame.nodes[4];
  std::swap(first, second);
  if (inspector::progress_percent(frame) != 25 || inspector::progress_controls(frame)->number != &first ||
      inspector::progress_controls(frame)->slider != &second) return 10;
  auto fields = inspector::progress_fields(frame, 25);
  if (!fields.contains("children=demo/value:number,demo/slider:slider") || fields.contains("private") ||
      !fields.contains("editing=0") || !fields.contains("focused=1")) return 11;
  std::swap(first.key, second.key);
  first.focused = true;
  second.focused = false;
  fields = inspector::progress_fields(frame, 25);
  if (!fields.contains("children=demo/slider:number,demo/value:slider") || fields.contains("private") ||
      !fields.contains("editing=1") || !fields.contains("focused=0")) return 12;
  const auto rejects = [&](auto edit) {
    auto copy = frame;
    edit(copy.nodes);
    return !inspector::progress_percent(copy);
  };
  if (!rejects([](auto& n) { n[2].role = AccessibilityRole::text_input; }) ||
      !rejects([](auto& n) { n[2].key = "demo/private"; }) ||
      !rejects([](auto& n) { n[3].element_id = n[4].element_id; }) ||
      !rejects([](auto& n) { n[4].key = n[3].key; }) ||
      !rejects([](auto& n) { n[4].role = n[3].role; }) ||
      !rejects([](auto& n) { n[4].focused = true; }) ||
      !rejects([](auto& n) { n[4].bounds->origin.x = std::numeric_limits<float>::infinity(); }) ||
      !rejects([](auto& n) { n[4].value = "50%"; }) ||
      !rejects([](auto& n) { n[3].parent = 0; }) ||
      !rejects([](auto& n) { n[3].role = AccessibilityRole::button; }) ||
      !rejects([](auto& n) { n[3].key = "demo/private"; }) ||
      !rejects([](auto& n) { n.emplace_back(); })) return 13;
  frame.nodes.pop_back();
  return inspector::progress_percent(frame) == 25 ? 0 : 14;
}
} // namespace

int main() {
  using namespace cgpui;
  FrameSample frame;
  frame.statistics.present_count = 1;
  frame.nodes.resize(3);
  auto& bar = frame.nodes[1];
  auto& slider = frame.nodes[2];
  bar.key = "demo/bar";
  slider.key = "demo/slider";
  bar.role = AccessibilityRole::label;
  slider.role = AccessibilityRole::slider;
  bar.parent = slider.parent = 0;
  bar.bounds = slider.bounds = Rect{{}, {100, 20}};
  slider.focusable = true;
  slider.element_id = ElementId{7};
  slider.name = "private-name";
  bar.text = "private-text";
  frame.nodes[0].value = "private-field";
  for (int value : {0, 25, 100}) {
    slider.value = bar.value = std::to_string(value) + "%";
    if (inspector::progress_percent(frame) != value) return 1;
    const auto fields = inspector::progress_fields(frame, value);
    if (fields.contains("private") || !fields.contains("percent=" + std::to_string(value))) return 2;
  }
  for (auto bad : {"", "%", "101%", "-1%", "-0%", "025%", "7.25%", "2%secret", "25% something%", "a%"}) {
    slider.value = bar.value = bad;
    if (inspector::progress_percent(frame)) return 3;
  }
  slider.value = "25%";
  if (inspector::progress_percent(frame)) return 4;
  bar.value = slider.value;
  slider.role = AccessibilityRole::button;
  if (inspector::progress_percent(frame)) return 5;
  slider.role = AccessibilityRole::slider;
  slider.key = "demo/bar";
  if (inspector::progress_percent(frame)) return 6;
  slider.key = "demo/slider";
  frame.nodes.emplace_back();
  if (inspector::progress_percent(frame)) return 7;
  frame.nodes.pop_back();
  return controls(std::move(frame));
}
