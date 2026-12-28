#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_routes() {
  check_limits({
    {"src/ui/element_tree_flex_routes.cpp", 120},
    {"src/ui/element_tree_owned_dispatch_internal.hpp", 35},
    {"src/ui/element_tree_owned_dispatch.cpp", 60},
    {"tests/ui/flex_routes_test.cpp", 145},
    {"tests/ui/flex_routes_runtime.hpp", 115},
  });
  require(has(read("tests/ui/mcpp.toml"), "flex_routes_test.cpp") &&
              has(read("tests/ui/flex_routes_test.cpp"), "accessibility_snapshot(") &&
              has(read("tests/ui/flex_routes_runtime.hpp"), "WindowRuntime runtime("),
          "verify Flex item routing with the public accessibility and keyboard entry points");
  require(has(read("src/ui/runtime_event_route_dispatch.cpp"), "OwnedRouteDispatch") &&
              has(read("src/ui/runtime_window_element_routing.cpp"), "OwnedRouteDispatch") &&
              has(read("src/ui/element_style_nodes.cpp"), "OwnedRouteDispatch::routed(") &&
              has(read("src/ui/element_tree_owned_dispatch.cpp"), "OwnedRouteDispatch::~OwnedRouteDispatch") &&
              !has(read("include/cgpui/ui/element_core.hpp"), "OwnedRouteDispatch"),
          "suppression of duplicate block forwarding must stay scoped to routed events in both windows");
  const auto routes = read("src/ui/element_tree_flex_routes.cpp");
  const auto tree = read("src/ui/element_tree_traversal.cpp");
  require(has(routes, "ElementTree::refresh_flex_routes()") && has(routes, "ElementTree::flex_target(") &&
              has(routes, "->css_style()") && has(routes, "->flex_item().collapsed") &&
              !has(routes, "on_mount(") && !has(routes, "->layout(") && !has(routes, "->paint(") &&
              !has(routes, "stable_sort(") && !has(routes, ".order") &&
              has(tree, "refresh_flex_routes()") && has(tree, "source_children(") &&
              has(read("src/ui/element_tree_accessibility.cpp"), "source_children(") &&
              has(read("src/ui/element_tree_storage.cpp"), "flex_target(id)") &&
              !has(read("include/cgpui/ui/element_tree.hpp"), "FlexElement"),
          "route CSS Flex items from the live tree in source order without replaying the owning container");
}

} // namespace framework_checks
