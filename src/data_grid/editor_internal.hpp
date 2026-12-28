#pragma once

#include "cgpui/data_grid/editor.hpp"
#include "cgpui/ui/text_model.hpp"

namespace cgpui {

struct GridEditor::State {
  GridKey key;
  TextModel model;
  Rect cell;
  Rect content;
  Style style;
  float scroll = 0;
  bool retired = false;
  bool clipboard_busy = false;

  void keyboard(const KeyboardKey& key, const WindowRuntimeContext& cx);
  void composition(const ImeComposition& ime);
};

} // namespace cgpui
