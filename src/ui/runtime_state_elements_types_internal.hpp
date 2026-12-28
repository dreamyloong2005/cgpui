#pragma once

#include "cgpui/ui/window_runtime.hpp"
#include "runtime_state_input_types_internal.hpp"

namespace cgpui {

struct WindowRuntime::StaticRenderInstallResult {
  bool installed = false;
  ElementId root_id;
  std::size_t node_count = 0;
};

struct WindowRuntime::WindowElementHost {
  std::unique_ptr<ElementTree> tree;
  StaticElementTreeView static_tree;
  bool view_rendered = false;
  std::unordered_map<std::uint64_t, CursorShape> cursors;
  std::optional<TextPointerSelectionDrag> text_drag;
  std::optional<ImeTextInputPlacement> ime_placement;
  std::unordered_map<std::uint64_t, TextModel*> text_models;
  std::vector<TextEditBinding> text_edits;
};

} // namespace cgpui
