#include "cgpui/ui/keyed_widget_tree.hpp"

#include "../runtime_state_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/text_model.hpp"

namespace cgpui {
namespace {
bool usable(const ElementTree& tree, ElementId id) {
  for (;;) {
    const auto* element = tree.get(id);
    if (!element || !element->enabled()) return false;
    const auto parent = tree.parent(id);
    if (!parent) return true;
    id = *parent;
  }
}

void retire_input(ViewInputState& input, const ElementTree& tree) {
  const auto clear = [&](std::optional<ElementId>& id) {
    if (id && !usable(tree, *id)) id.reset();
  };
  clear(input.pointer_down_element_id);
  clear(input.clicked_element_id);
  clear(input.dragging_element_id);
  if (!input.dragging_element_id) input.dragging = false;
  clear(input.active_element_id);
  clear(input.hovered_element_id);
  auto& owner = input.pointer_capture_owner;
  if (owner && owner->is_element() && !usable(tree, *owner->element_id())) {
    owner.reset();
    input.pointer_captured = false;
  }
  auto& focus = input.keyboard_focus_element_owner;
  if (focus && (!usable(tree, *focus) || !tree.get(*focus)->focusable())) {
    focus.reset();
    input.keyboard_focused = input.keyboard_focus_owner.has_value();
  }
}
} // namespace

void KeyedWidgetTree::retire_forgotten_leaves(const WindowRuntimeContext& cx) {
  if (forgotten_.empty() || runtime_ != &cx.runtime || window_ != cx.window_runtime_id) return;
  auto* tree = cx.runtime.mutable_element_tree(window_);
  if (!tree || tree != installed_) return;
  // Leave the old geometry intact until the next install. Drop local state
  // only after input retirement: a bound model may live in that state.
  std::vector<decltype(ElementTree::Node::states)> retired;
  for (auto& node : tree->nodes_) {
    if (node.children.empty() && forgotten(*node.element)) {
      node.element->set_enabled(false);
      retired.emplace_back().swap(node.states);
    }
  }
  if (!retired.empty()) publish(cx, nullptr, tree);
}

void KeyedWidgetTree::publish(const WindowRuntimeContext& cx, std::unique_ptr<ElementTree> replacement,
                              ElementTree* previous) {
  const auto* tree = replacement ? replacement.get() : previous;
  auto& runtime = cx.runtime;
  auto& state = *runtime.state_;
  auto* record = runtime.find_window_runtime_record(window_);
  const bool root = window_ == runtime.root_window_runtime_id();
  const auto before = root ? runtime.input_state() : record->input;
  auto input = before;
  retire_input(input, *tree);

  // Cursor registrations belong to this window only. Never accumulate
  // tombstones for monotonically allocated ids.
  auto& cursors = root ? state.elements.element_cursors_
                       : state.elements.window_element_hosts_[window_.value].cursors;
  if (previous) {
    for (const auto& node : previous->nodes_) {
      if (replacement && tree->get(node.id)) continue;
      if (!replacement && (!node.children.empty() || !forgotten(*node.element))) continue;
      cursors.erase(node.id.value);
      auto& models = root ? state.text.text_models_
                          : state.elements.window_element_hosts_.at(window_.value).text_models;
      if (auto it = models.find(node.id.value); it != models.end()) {
        it->second->cancel_composition();
        models.erase(it);
      }
    }
  }
  for (const auto& node : tree->nodes_) {
    const auto cursor = static_cast<const WidgetNodeElement&>(*node.element).node().cursor;
    if (cursor && node.element->enabled()) cursors[node.id.value] = *cursor;
    else cursors.erase(node.id.value);
  }
  if (before.hovered_element_id) {
    const auto it = cursors.find(before.hovered_element_id->value);
    input.cursor_shape = input.hovered_element_id && it != cursors.end()
        ? it->second : CursorShape::default_arrow;
  }
  if (before.keyboard_focus_element_owner != input.keyboard_focus_element_owner) {
    if (root) state.actions.pending_key_binding_sequence_.clear();
    if (auto* model = runtime.text_model_for_window(window_)) model->cancel_composition();
  }
  auto& drag = root ? state.input.text_pointer_selection_drag_
                    : state.elements.window_element_hosts_.at(window_.value).text_drag;
  if (drag && !usable(*tree, drag->element_id)) drag.reset();
  if (root) {
    auto& current = state.input;
    current.keyboard_focus_element_owner_ = input.keyboard_focus_element_owner;
    current.pointer_capture_owner_ = input.pointer_capture_owner;
    current.hovered_element_id_ = input.hovered_element_id;
    current.active_element_id_ = input.active_element_id;
    current.cursor_shape_ = input.cursor_shape;
    current.input_ = input;
    runtime.sync_root_input_record();
  } else {
    record->input = input;
  }

  // All state is coherent before platform operations, which can reenter.
  // Re-read the window after each callback; it may have closed or recaptured.
  if (replacement) cx.set_element_tree(std::move(replacement));
  else if (root) runtime.apply_focused_text_ime_placement();
  else runtime.apply_record_ime_placement(*record);
  const auto live = [&]() { return runtime.window_runtime_record(cx.window_runtime_id); };
  if (before.pointer_captured && !input.pointer_captured) {
    if (const auto* r = live(); r && r->active && !r->input.pointer_captured)
      cx.platform_window.set_pointer_capture(false);
  }
  if (before.cursor_shape != input.cursor_shape) {
    if (const auto* r = live(); r && r->active && r->input.cursor_shape == input.cursor_shape) {
      if (root) runtime.apply_cursor_shape(input.cursor_shape);
      else cx.platform_window.set_cursor(input.cursor_shape);
    }
  }
}
} // namespace cgpui
