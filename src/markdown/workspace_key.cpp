#include "workspace_internal.hpp"
#include "block_prefix_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>

namespace cgpui::markdown {

bool Workspace::State::key(const KeyboardKey& event, const WindowRuntimeContext& cx) {
  if (event.action != KeyAction::pressed || event.modifiers.alt) return false;
  const auto code = event.key_code;
  if (preedit) {
    if (code == 27) cancel_composition();
    return true;
  }
  if (code == 117) {
    exit_table_range();
    visual = {};
    rich = !rich;
    cx.request_keyboard_focus(ids[rich]);
    return true;
  }
  if (rich && range_key(event)) return true;
  const bool shift = event.modifiers.shift;
  const bool command = event.modifiers.control || event.modifiers.super;
  const auto& doc = editor.document();
  const auto head = editor.head();
  const auto row = doc.line_at(head);
  const auto from = doc.line_start(row);
  const auto select = [&](std::size_t at) {
    visual = {};
    return editor.select(shift ? editor.anchor() : at, at);
  };
  if (command) {
    if (code == 'B' || code == 'I' || (shift && code == 'X')) {
      if (!event.repeated) (void)editor.toggle_marker(code == 'B' ? "**" : code == 'I' ? "*" : "~~");
      return true; // Never fall through to Cut, even on refused formatting.
    }
    if (rich && !event.repeated) {
      if (code == 'J') return editor.indent_list(shift ? -1 : 1);
      if (code == 'K') return editor.quote_lines(shift ? -1 : 1);
      if (code == 'T' && shift) return editor.toggle_task();
      if (code == 'H' && shift) return editor.cycle_heading();
      if (code == 'G' && shift) return editor.toggle_code_fence();
      if ((code == 'P' || code == 'N') && shift) {
        const auto target = code == 'P' ? destination() : destination(true);
        if (!target) return false;
        const bool reverse = editor.anchor() > head;
        if (!editor.select(reverse ? target->end : target->begin,
                           reverse ? target->begin : target->end)) return false;
        if (code == 'N') return true;
        rich = false;
        cx.request_keyboard_focus(ids[0]);
        return true;
      }
    }
    if (rich && !shift && (code == 37 || code == 39))
      return editor.move_table_cell(code == 37 ? -1 : 1);
    if (rich && shift) {
      if ((code == 'L' || code == 'R' || code == 'C' || code == 'D') && editor.table_alignment()) {
        if (!event.repeated) {
          const auto value = code == 'L' ? TableAlignment::left : code == 'R' ? TableAlignment::right :
                             code == 'C' ? TableAlignment::center : TableAlignment::automatic;
          (void)editor.set_table_alignment(value);
        }
        return true;
      }
      switch (code) {
        case 'E': return editor.select_table_cell();
        case 13: return event.repeated || editor.insert_table_column();
        case 46: return event.repeated || editor.remove_table_column();
        case 8: return event.repeated || editor.remove_table_row();
        default: break;
      }
    }
    switch (code) {
      case 'A': return editor.select(0, doc.source().size());
      case 'Z': return shift ? editor.redo() : editor.undo();
      case 'Y': return editor.redo();
      case 13: return !shift && (event.repeated || editor.toggle_task() ||
                                 (doc.line_at(editor.anchor()) == row && editor.insert_table_row()));
      case 'C':
      case 'X':
      case 'V': return clipboard_key(event, cx);
      case 35: return select(doc.source().size());
      case 36: return select(0);
      default: return false;
    }
  }
  if (rich && !shift && (code == 8 || code == 13) && heading_edge(code == 13)) return true;
  switch (code) {
    case 8:
      if (rich && !shift && head == editor.anchor() && detail::exposes_fence(doc, head)) return true;
      if (!rich) return editor.backspace();
      if (shift || !editor.remove_block_prefix()) (void)editor.erase_visible(-1);
      return true;
    case 46:
      if (!rich) return editor.erase_forward();
      (void)editor.erase_visible(1);
      return true;
    case 13: {
      if (rich && !shift) {
        (void)editor.break_visible();
        return true;
      }
      const auto first = doc.source().find_first_of("\r\n");
      if (first == std::string_view::npos || doc.source()[first] == '\n') return editor.replace("\n");
      return editor.replace(doc.source().substr(first, 2) == "\r\n" ? "\r\n" : "\r");
    }
    case 35: return select(from + doc.line(row).size());
    case 36: return select(from);
    case 37: case 39: {
      const auto direction = code == 37 ? -1 : 1;
      if (auto moved = move_visual(code == 39, shift)) return *moved;
      return rich ? editor.move_visible(direction, shift) : editor.move(direction, shift);
    }
    case 33: case 34: case 38: case 40: {
      const auto step = code < 35 ? capacity : 1;
      const auto next = code == 33 || code == 38 ? row - std::min(step, row)
                                                  : std::min(row + step, doc.line_count() - 1);
      const auto begin = doc.line_start(next);
      auto at = begin + std::min(head - from, doc.line(next).size());
      while (!select(at) && at > begin) --at;
      return true;
    }
    default: return false;
  }
}

} // namespace cgpui::markdown
