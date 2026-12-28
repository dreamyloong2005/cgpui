#include "grid/syntax_checks.hpp"
#include "grid/calculation_checks.hpp"
#include "flex/lengths_checks.hpp"
#include "flex/css_checks.hpp"
#include "flex/layout_checks.hpp"
#include "flex/reference_checks.hpp"
#include "flex/adapter_checks.hpp"
#include "flex/crash_checks.hpp"
#include "flex/visual_checks.hpp"
#include "flex/manual_checks.hpp"
#include "flex/fragment_paint_checks.hpp"
#include "flex/flow_table_checks.hpp"
#include "flex/position_checks.hpp"
#include "flex/scroll_checks.hpp"
#include "flex/form_checks.hpp"
#include "flex/figure_checks.hpp"
#include "flex/stack_checks.hpp"
#include "grid/cssom_checks.hpp"
#include "grid/interfaces_checks.hpp"
#include "grid/lanes_checks.hpp"
#include "grid/layout_checks.hpp"
#include "grid/position_checks.hpp"
#include "grid/writing_checks.hpp"
#include "grid/lane_hosts_checks.hpp"
#include "grid/wpt_hosts_checks.hpp"
#include <iostream>

// Framework fixes after C9: the shared runner invokes focused guards.
int main() {
  using namespace framework_checks;
  try {
    check_limits({
      {"src/ui/element_layout_placement.cpp", 120},
      {"src/ui/element_stack_paint.cpp", 40},
      {"src/ui/element_tree_traversal.cpp", 150},
      {"src/ui/runtime_window_element_host_internal.hpp", 45},
      {"include/cgpui/ui/detail/window_runtime_window_element_host_declarations.hpp", 45},
      {"src/ui/runtime_state_elements_types_internal.hpp", 45},
      {"src/ui/runtime_window_element_trees.cpp", 120},
      {"src/ui/runtime_window_element_routing.cpp", 110},
      {"src/platform/win32/win32_uia_item_patterns_internal.hpp", 60},
      {"src/platform/win32/win32_uia_item_patterns.cpp", 90},
      {"src/platform/win32/win32_uia_item_pattern_state.cpp", 90},
      {"tests/architecture/framework_fixes_checks.hpp", 55},
      {"tests/architecture/grid/syntax_checks.hpp", 90},
      {"tests/architecture/grid/calculation_checks.hpp", 55},
      {"tests/architecture/grid/cssom_checks.hpp", 65},
      {"tests/architecture/grid/interfaces_checks.hpp", 120},
      {"tests/architecture/grid/lanes_checks.hpp", 140},
      {"tests/architecture/grid/layout_checks.hpp", 210},
      {"tests/architecture/grid/position_checks.hpp", 60},
      {"tests/architecture/grid/writing_checks.hpp", 60},
      {"tests/architecture/grid/lane_hosts_checks.hpp", 90},
      {"tests/architecture/grid/wpt_hosts_checks.hpp", 230},
    });
    check_grid_syntax();
    check_grid_calculation();
    check_flex_lengths();
    check_flex_css();
    check_flex_layout();
    check_flex_reference();
    check_flex_adapters();
    check_flex_crash();
    check_flex_visual();
    check_flex_manual();
    check_flex_fragment_paint();
    check_flex_flow_table();
    check_flex_position_checks();
    check_flex_scroll_adapters();
    check_flex_form_controls();
    check_flex_figure_controls();
    check_flex_stack();
    check_grid_cssom();
    check_grid_interfaces();
    check_grid_lanes();
    check_grid_layout();
    check_grid_position();
    check_grid_writing();
    check_grid_lane_hosts();
    check_grid_wpt_hosts();
    // Item 1: containers place children with place_layout (window
    // coordinates at any depth); the widget tree uses ElementTree hit tests.
    require(has(read("src/ui/element_style_nodes.cpp"), "place_layout(") &&
                has(read("src/ui/element_flex_layout.cpp"), "place_layout("),
            "containers place children through Element::place_layout");
    require(has(read("src/ui/element_flex_layout.cpp"), "resolve_flex_cross(") &&
                has(read("src/ui/element_flex_cross.cpp"), "child.layout(probe)") &&
                has(read("tests/ui/grid_wpt_algorithm_prose.hpp"), "FlexElement>") &&
                !has(read("tests/ui/grid_wpt_host_dispatch.hpp"), "AlgorithmProse"),
            "measure hypothetical flex cross sizes in the native layout, not the WPT adapter");
    require(has(read("src/ui/element_tree_traversal.cpp"), "hit_test_subtree("),
            "ElementTree hit-tests its tree children");
    require(!std::filesystem::exists(
                std::filesystem::path(CGPUI_SOURCE_ROOT
                                          ? CGPUI_SOURCE_ROOT
                                          : ".") /
                "src/ui/workbench/widget_root_element.cpp") &&
                !has(read("include/cgpui/ui/widget_tree.hpp"), "WidgetRootElement"),
            "the widget tree has no private hit-test root");
    // Item 2: window records own their element tree; the widget tree
    // installs it for every window through the runtime context.
    require(has(read("src/ui/runtime_state_elements_internal.hpp"),
                "runtime_window_element_host_internal.hpp") &&
                has(read("src/ui/runtime_state_elements_types_internal.hpp"),
                    "struct WindowRuntime::WindowElementHost") &&
                has(read("include/cgpui/ui/detail/window_runtime_window_element_host_declarations.hpp"),
                    "set_element_tree_for_window("),
            "window element state is private and its bridge remains declaration-only");
    require(has(read("src/ui/runtime_event_windows.cpp"),
                "dispatch_record_event_through_elements(") &&
                has(read("src/ui/runtime_context_input.cpp"),
                    "set_element_tree_for_window(window_runtime_id") &&
                !has(read("src/ui/workbench/widget_tree_builder.cpp"),
                     "root_window_runtime_id()"),
            "every window runtime routes through its own element tree");
    // Item 3: one render-finished semaphore per swapchain image, recreated
    // with the swapchain.
    require(has(read("src/renderer/vulkan/vulkan_state_internal.hpp"),
                "std::vector<VkSemaphore> render_finished_") &&
                has(read("src/renderer/vulkan/vulkan_presentation.cpp"),
                    "render_finished_[image_index]") &&
                has(read("src/renderer/vulkan/vulkan_resize.cpp"),
                    "create_render_finished_semaphores()"),
            "render-finished semaphores are indexed by the acquired image");
    // Item 4: ExpandCollapse / SelectionItem live in a tear-off, so the
    // provider object header stays within its limit.
    require(has(read("src/platform/win32/win32_uia_patterns.cpp"),
                "get_win32_uia_item_pattern(") &&
                !has(read("src/platform/win32/win32_uia_provider_object_internal.hpp"),
                     "IExpandCollapseProvider"),
            "item patterns are a tear-off of the UIA provider");
    require(!has(read("mcpp.toml"), "framework_fixes"),
            "framework fix targets stay out of the root mcpp.toml");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
