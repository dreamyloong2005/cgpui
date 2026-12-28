#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/text_model.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

struct Empty final : View {
  void paint(PaintList&, Size) override {}
};

// A synchronous clipboard service can pump callbacks before returning success.
struct Service final : Clipboard {
  std::function<void()> callback;
  std::string written;
  std::optional<std::string> read_text() const override {
    callback();
    return "X";
  }
  bool write_text(std::string_view value) override {
    written = value;
    callback();
    return true;
  }
};

enum class Change { none, focus, shared_model, rebind, collapse, anchor, reverse, revision };

struct Transfer {
  Service service;
  TextModel source{"abcd"}, other{"abcd"};

  bool run(const WindowRuntimeContext& cx, bool cut, Change change) {
    constexpr ElementId first{21}, second{22};
    source.set_selection(1, 3);
    other.set_selection(1, 3);
    cx.bind_text_model(first, &source);
    cx.bind_text_model(second, change == Change::shared_model ? &source : &other);
    cx.focus(first);
    const auto test = cx.test_context();
    test.set_clipboard(&service);
    unsigned calls = 0;
    service.callback = [&] {
      ++calls;
      switch (change) {
        case Change::none: break;
        case Change::focus:
        case Change::shared_model: cx.focus(second); break;
        case Change::rebind: cx.bind_text_model(first, &other); break;
        case Change::collapse: source.set_selection(1, 1); break;
        case Change::anchor: source.set_selection(0, 3); break;
        case Change::reverse: source.set_selection(3, 1); break;
        case Change::revision:
          // Same text, model, anchor and head after undo. The interrupted
          // transfer must not invalidate the new redo branch.
          source.insert_text("Y");
          (void)source.undo();
          break;
      }
    };
    const bool applied = cut ? test.cut_selection_to_clipboard() : test.paste_clipboard_text();
    service.callback = {};
    CHECK(calls == 1 && applied == (change == Change::none));
    // A completed write cannot be recalled. Only the corresponding deletion is aborted.
    CHECK(service.written == (cut ? "bc" : ""));
    CHECK(other.text() == "abcd" && other.selection_anchor() == 1 && other.cursor() == 3 && !other.can_undo());
    const bool switched = change == Change::focus || change == Change::shared_model;
    CHECK(test.input_state().keyboard_focus_element_owner == (switched ? second : first));
    if (change == Change::none) {
      CHECK(source.text() == (cut ? "ad" : "aXd") && source.cursor() == (cut ? 1U : 2U));
      CHECK(source.selection().collapsed && source.undo() && source.text() == "abcd");
      return true;
    }
    CHECK(source.text() == "abcd" && !source.can_undo());
    const auto anchor = change == Change::anchor ? 0U : change == Change::reverse ? 3U : 1U;
    CHECK(source.selection_anchor() == anchor);
    CHECK(source.cursor() == (change == Change::reverse || change == Change::collapse ? 1U : 3U));
    if (change == Change::revision) {
      CHECK(source.edit_history_status().revision > 0 && source.redo() && source.text() == "aYd");
    } else {
      CHECK(source.edit_history_status().revision == 0);
    }
    return true;
  }
};

bool exercise(bool child, bool cut, Change change) {
  Transfer transfer; // Models and clipboard outlive both windows.
  TestApp app;
  const auto window = app.open_window(WindowOptions{}, std::make_unique<Empty>());
  bool passed = false;
  window.window().with_context([&](const WindowRuntimeContext& cx) {
    if (child) passed = transfer.run(cx, cut, change);
    else Window(cx.runtime, cx.runtime.root_window_runtime_id()).with_context(
        [&](const WindowRuntimeContext& root) { passed = transfer.run(root, cut, change); });
  });
  return passed;
}
} // namespace

int main() {
  for (bool child : {false, true}) for (bool cut : {false, true}) {
    for (auto change : {Change::none, Change::focus, Change::shared_model, Change::rebind,
                        Change::collapse, Change::anchor, Change::reverse, Change::revision}) {
      if (!exercise(child, cut, change)) {
        std::cerr << "child=" << child << " cut=" << cut << " change=" << static_cast<int>(change) << '\n';
        return 1;
      }
    }
  }
  return 0;
}
