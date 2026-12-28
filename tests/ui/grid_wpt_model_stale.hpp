#pragma once

#include "grid_wpt_stale_document.hpp"
#include "window_runtime_test_support.hpp"

namespace grid_wpt::stale {

// designMode makes the body the editing host, not the nested plaintext
// span. The missing plugin is not a sequential focus stop either.
class Body final : public cgpui::Element {
 public:
  explicit Body(cgpui::TextModel& text) : text_(text) {}
  bool focusable() const override { return design_; }
  void focus(const cgpui::ElementFocusContext& c) override {
    if (!design_ || c.element_id != id()) throw std::runtime_error("unexpected keyboard focus");
    text_.set_selection(0, 0);
    trace += 'F';
  }

  void design_mode(cgpui::WindowRuntime& runtime) {
    design_ = true;
    runtime.bind_text_model(id(), &text_);
    trace += 'D';
  }

  void insert_empty_div(cgpui::WindowRuntime& runtime) {
    // The synchronous execCommand runs before either asynchronous Actions.send
    // is delivered. There is no selection range yet: insertion returns false.
    // Never map an existing range to that no-op.
    if (!design_ || runtime.focused_text_model() || runtime.input_state().keyboard_focus_element_owner)
      throw std::runtime_error("InsertHTML with an active selection is unsupported");
    trace += '-';
  }

  cgpui::EventResult handle_event(const cgpui::PlatformEvent& event,
                                  const cgpui::ElementEventContext& c) override {
    using namespace cgpui;
    if (c.target_element_id != id()) throw std::runtime_error("misrouted document key");
    if (const auto* key = std::get_if<KeyboardKey>(&event)) {
      const bool down = key->action == KeyAction::pressed;
      if (key->key_code == 9) trace += down ? 't' : 'T';
      else if (key->key_code == 'X') trace += down ? 'x' : 'X';
      else throw std::runtime_error("unexpected document key");
    } else if (const auto* input = std::get_if<TextInput>(&event)) {
      if (!design_ || input->text != "X" || !text_.can_undo() || text_.cursor() != 1)
        throw std::runtime_error("document text insertion did not commit");
      trace += 'i';
    }
    return EventResult::unhandled();
  }

  std::string trace;

 private:
  cgpui::TextModel& text_;
  bool design_ = false;
};

inline std::string replay(const Request& r) {
  using namespace cgpui;
  const auto& box = r.boxes.front();
  const bool edit = box.get("plaintext");
  if (r.boxes.size() != 1 || r.underlying.empty() || r.underlying.size() > 100 ||
      (!r.to.empty() && r.to != std::string(edit ? 1 : 8, '\t') + "X"))
    throw std::runtime_error("invalid keyboard Grid document");
  TextModel caption(r.underlying);
  auto tree = std::make_unique<ElementTree>();
  auto body = std::make_unique<Body>(caption);
  auto& host = *body;
  const auto root = tree->set_root(std::move(body));
  Document page(*tree, r, caption);
  if (r.to.empty()) return "|" + page.paint();

  RuntimeFixture fixture;
  WindowRuntime runtime(fixture.app, fixture.view, [&](const RenderSurfaceDescriptor&) {
    return Result<Renderer*>{&fixture.renderer};
  });
  runtime.set_element_tree(std::move(tree));
  bool started = false;
  std::string result;
  runtime.set_after_frame_callback([&](const WindowRuntimeContext&) {
    if (std::exchange(started, true)) return;
    if (box.get("append_highlight")) {
      page.append_highlight(box);
      host.trace += '+';
    }
    if (box.get("design_mode")) host.design_mode(runtime);
    if (box.get("insert_div")) host.insert_empty_div(runtime);
    if (!edit) runtime.request_keyboard_focus(root); // body is the default event target
    runtime.request_layout();
    page.flush();
    auto& send = fixture.window.callback;
    for (unsigned char key : r.to) {
      send(KeyboardKey{.key_code=key, .action=KeyAction::pressed});
      if (key == 'X' && runtime.focused_text_model()) send(TextInput{.text="X"});
      send(KeyboardKey{.key_code=key, .action=KeyAction::released});
      if (runtime.input_state().keyboard_focus_element_owner != root)
        throw std::runtime_error("document lost keyboard route");
      page.flush();
    }
    result = host.trace + "|" + page.paint();
  });
  if (runtime.run(WindowDescriptor{}) || result.empty())
    throw std::runtime_error("keyboard document did not render");
  return result;
}

} // namespace grid_wpt::stale
