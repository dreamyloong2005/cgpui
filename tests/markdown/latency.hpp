#pragma once

#include "probe_view.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <string>
#include <string_view>

namespace markdown_probe {

// Wall time on the host, not physical input-to-display latency. Observer
// publication precedes after_frame. Verify the frame after stopping the clock.
class Latency {
 public:
  using Clock = std::chrono::steady_clock;
  static constexpr std::size_t rounds = 30;

  bool begin(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
             const cgpui::FrameSample& frame, std::string_view text) {
    const auto& editor = scene.workspace.editor();
    const auto& doc = editor.document();
    if (editor.head() != 2 || editor.anchor() != 2 || !doc.line(0).starts_with("# "))
      return fail("initial caret");
    bytes_ = doc.source().size();
    original_ = doc.line(0);
    edited_ = original_;
    edited_.insert(2, text);
    prefix_ = "Line 1 of " + std::to_string(doc.line_count()) + ": ";
    event_ = cgpui::TextInput{.text = std::string(text)};
    return inject(scene, cx, frame.key);
  }

  bool observe(lab::markdown::Scene& scene, const cgpui::ViewContext& cx,
               const cgpui::FrameSample& frame, const cgpui::NodeSample& source,
               const cgpui::NodeSample& preview, Clock::time_point arrived, ProbeView::Work work) {
    if (frame.key != expected_ || frame.statistics.present_count != 1 ||
        frame.statistics.frame_index != cx.frame_index) return fail("unexpected present");
    const auto& workspace = scene.workspace;
    const auto& editor = workspace.editor();
    const auto& doc = editor.document();
    const auto size = edited_.size() - original_.size();
    const auto delta = undo_ ? 0 : size;
    const auto& line = undo_ ? original_ : edited_;
    if (doc.source().size() != bytes_ + delta || doc.line(0) != line ||
        editor.head() != 2 + delta || editor.anchor() != editor.head() ||
        editor.can_undo() == undo_ || editor.can_redo() != undo_ ||
        editor.history_bytes() != size) return fail("edit or history mismatch");
    if (workspace.preview_active() || workspace.first_line() || workspace.composing() ||
        source.value != prefix_ + line || preview.value != prefix_ + line.substr(2))
      return fail("source/preview mismatch");
    reparsed_ = std::max(reparsed_, doc.parsed_blocks());
    projected_ = std::max(projected_, work.projected);
    passes_ += work.passes;
    if (!doc.parsed_blocks() || reparsed_ > 3 || work.projected != 1) return fail("non-local edit");

    auto& samples = undo_ ? undos_ : inserts_;
    samples[completed_] = std::chrono::duration<double, std::milli>(arrived - sent_).count();
    if (undo_) ++completed_;
    undo_ = !undo_;
    return complete() || inject(scene, cx, frame.key);
  }

  bool complete() const { return completed_ == rounds; }
  std::size_t completed() const { return completed_; }

  void report() const {
    std::cout << "markdown.latency input=injected clock=cpu_wall endpoint=after_frame"
              << " present=verified physical_input=0 rounds=" << completed_
              << " max_reparsed=" << reparsed_ << " max_projected=" << projected_ << " layouts=" << passes_;
    print("insert", inserts_);
    print("undo", undos_);
    std::cout << std::endl;
  }

 private:
  using Samples = std::array<double, rounds>;
  Samples inserts_{}, undos_{};
  std::size_t completed_ = 0, bytes_ = 0, reparsed_ = 0, projected_ = 0, passes_ = 0;
  bool undo_ = false;
  cgpui::FrameKey expected_{};
  Clock::time_point sent_{};
  cgpui::PlatformEvent event_{cgpui::TextInput{}};
  std::string original_, edited_, prefix_;

  bool inject(lab::markdown::Scene& scene, const cgpui::ViewContext& cx, cgpui::FrameKey key) {
    expected_ = key;
    ++expected_.present_sequence;
    sent_ = Clock::now();
    if (undo_) cx.test_context().dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
    else if (!scene.handle_event(event_, cx).consumed) return fail("text rejected");
    cx.request_render();
    return true;
  }

  bool fail(const char* why) const {
    std::cerr << "markdown.latency failed round=" << completed_ + 1
              << " action=" << (undo_ ? "undo" : "insert") << " reason=" << why << '\n';
    return false;
  }

  static void print(const char* name, Samples samples) {
    std::ranges::sort(samples);
    // Nearest-rank percentiles: entries 15 and 29 of 30, one-based.
    std::cout << ' ' << name << "_p50_ms=" << samples[(rounds * 50 + 99) / 100 - 1]
              << ' ' << name << "_p95_ms=" << samples[(rounds * 95 + 99) / 100 - 1]
              << ' ' << name << "_max_ms=" << samples.back();
  }
};

} // namespace markdown_probe
