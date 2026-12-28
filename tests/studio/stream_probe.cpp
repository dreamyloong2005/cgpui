#include "stream_probe.hpp"
#include "../support/native_probe_surface.hpp"
#include "../support/native_plot_transfer.hpp"

#include <algorithm>
#include <iostream>

namespace studio_stream {
using namespace cgpui;
using namespace lab::studio;
namespace {
constexpr cgpui::charts::Range history{125'000, 374'999};
} // namespace

void Probe::Samples::print(std::string_view action) const {
  const auto show = [&](std::string_view name, auto times) {
    std::ranges::sort(times);
    std::cout << ' ' << action << name << "_p50_ms=" << times[(rounds * 50 - 1) / 100]
              << ' ' << action << name << "_p95_ms=" << times[(rounds * 95 - 1) / 100];
  };
  show("", elapsed);
  show("_build", build);
}

Probe::Result Probe::fail(std::string_view reason) const {
  std::cerr << "studio.stream failed: " << reason << " phase=" << static_cast<int>(phase_)
            << " pair=" << pairs_ << " points=" << panels.signal.signal.size() << '\n';
  return Result::failed;
}

Probe::Result Probe::send(const ViewContext& cx) {
  ++expected_.present_sequence;
  phase_ = phase_ == Phase::edit ? Phase::undo : Phase::edit;
  // One update transaction per frame. The feed must not take input focus.
  started_ = Clock::now();
  if (mode != "control" && !panels.signal.append_signal(batch)) return fail("append");
  if (phase_ == Phase::edit) {
    if (!root->handle_event(TextInput{.text = std::string(text)}, cx).consumed) return fail("text");
  } else {
    cx.test_context().dispatch_keystroke({.key_code = 'Z', .modifiers = {.control = true}});
  }
  cx.request_render();
  return Result::pending;
}

bool Probe::verify(const FrameSample& frame) {
  const auto& notebook = panels.notebook.workspace;
  const auto& editor = notebook.editor();
  const auto& doc = editor.document();
  const bool edited = phase_ == Phase::edit;
  const auto& line = edited ? edited_ : title_;
  const auto delta = edited ? text.size() : 0;
  if (doc.blocks().size() != 10'000 || doc.blocks().back().id != tail_ ||
      doc.source().size() != original_.size() + delta || doc.line(0) != line ||
      editor.head() != 2 + delta || editor.anchor() != editor.head() ||
      editor.can_undo() != edited || editor.can_redo() != (phase_ == Phase::undo) ||
      editor.history_bytes() != (phase_ == Phase::ready ? 0 : text.size()) ||
      notebook.first_line() || notebook.preview_active() || notebook.composing()) return false;
  const auto step = 2 * pairs_ + (edited ? 1 : phase_ == Phase::undo ? 2 : 0);
  const bool compact = mode == "compact";
  const auto changed = mode == "full" || compact ? step : 0;
  const auto count = initial + (mode == "control" ? 0 : step * batch);
  const auto& viewport = panels.signal.chart.viewport();
  const auto m = panels.signal.chart.metrics();
  if (panels.signal.signal.size() != count || viewport.domain().high != count - 1 ||
      viewport.visible() != (mode == "history" ? history : viewport.domain()) ||
      m.visible != (mode == "history" ? 250'000 : count) || !m.vertices || !m.inspected ||
      m.width != baseline_.width || m.height != baseline_.height ||
      m.queries != baseline_.queries + changed || m.builds != baseline_.builds + changed ||
      m.uploads != baseline_.uploads + changed) return false;
  // The Markdown + Signal preset has only one image source. Glyph
  // traffic is separate and includes both panes and the Dock chrome.
  if (step) {
    const auto bytes = m.bytes - last_bytes_;
    const auto quads = compact ? frame.statistics.image_command_count : 1;
    if (!native_plot::submitted(frame.statistics, bytes, quads) ||
        (changed ? !native_plot::payload(compact, bytes, m) : bytes != 0)) {
      std::cerr << "stream transfer quads=" << frame.statistics.image_command_count
                << " skipped=" << frame.statistics.skipped_command_count
                << " requested=" << bytes << " plot=" << m.width << 'x' << m.height;
      if (const auto& r = frame.statistics.renderer_frame) {
        std::cerr << " sent=" << r->upload_bytes.image_byte_count << " draws=" << r->submitted_draws.image_count
                  << " dropped=" << r->dropped_draws.total_count << " exact=" << r->work.exact_match();
        const auto& a = r->work.planned_work;
        const auto& b = r->work.submitted_work;
        std::cerr << " batches=" << a.batch_count << '/' << b.batch_count
                  << " commands=" << a.command_count << '/' << b.command_count
                  << " draws=" << a.draw_count << '/' << b.draw_count
                  << " total=" << a.upload_byte_count << '/' << b.upload_byte_count
                  << " text=" << r->planned_draws.text_count << '/' << r->submitted_draws.text_count;
      }
      std::cerr << '\n';
      return false;
    }
    payloads_[step - 1] = bytes;
  }
  last_bytes_ = m.bytes;
  const auto node = [&](std::string_view name) {
    return std::ranges::find(frame.nodes, name, &NodeSample::name);
  };
  const auto source = node("Markdown source"), preview = node("Markdown preview"), signal = node("Chart");
  return source != frame.nodes.end() && preview != frame.nodes.end() && signal != frame.nodes.end() &&
         source->element_id && source->element_id == frame.input.keyboard_focus_element_owner &&
         source->value == prefix_ + line && preview->value == prefix_ + line.substr(2) &&
         signal->value.starts_with(std::to_string(m.visible) + " samples,");
}

Probe::Result Probe::step(const ViewContext& cx) {
  const auto arrived = Clock::now();
  const auto frame = observer->latest(cx.window_runtime_id);
  if (!frame || native_probe::backend_name(frame->backend.backend) != backend ||
      lab::dock::system_name(workspace.system) != system || !workspace.session.layout().valid() ||
      !frame->ui_timings || frame->statistics.present_count != 1 ||
      frame->statistics.frame_index != cx.frame_index) return fail("window, renderer or present");
  if (phase_ == Phase::data) {
    device_ = frame->backend;
    expected_ = frame->key;
    ++expected_.present_sequence;
    phase_ = Phase::stream;
    cx.test_context().dispatch_keystroke({.key_code = '8', .modifiers = {.control = true}});
    return Result::pending;
  }
  if (frame->key != expected_ || !native_probe::same_device(device_, frame->backend) ||
      frame->backend.device_generation != device_.device_generation ||
      !panels.ready(notes) || !panels.ready(plot) || panels.owner(notes) != cx.window_runtime_id ||
      panels.owner(plot) != cx.window_runtime_id) return fail("sequence, device or mounted panels");
  auto& notebook = panels.notebook.workspace;
  auto& editor = notebook.editor();
  const auto& doc = editor.document();
  auto& chart = panels.signal.chart;
  if (phase_ == Phase::stream) {
    if (doc.blocks().size() != 10'000 || !doc.line(0).starts_with("# ") ||
        !editor.select(2, 2) || (mode == "history" && !chart.viewport().show(history)))
      return fail("initial range");
    original_ = doc.source();
    title_ = doc.line(0);
    edited_ = title_;
    edited_.insert(2, text);
    prefix_ = "Line 1 of " + std::to_string(doc.line_count()) + ": ";
    tail_ = doc.blocks().back().id;
    phase_ = Phase::ready;
    ++expected_.present_sequence;
    cx.request_render();
    return Result::pending;
  }
  if (phase_ == Phase::ready) baseline_ = chart.metrics();
  if (!verify(*frame)) return fail("projection, focus, undo or visible chart");
  if (phase_ == Phase::ready) return send(cx);
  parsed_ = std::max(parsed_, doc.parsed_blocks());
  projected_ = std::max(projected_, notebook.projected_lines());
  if (parsed_ > 3 || !doc.parsed_blocks() || projected_ > 1) return fail("non-local edit");
  if (pairs_ >= warmup) {
    auto& samples = phase_ == Phase::edit ? edits_ : undos_;
    samples.elapsed[pairs_ - warmup] = std::chrono::duration<double, std::milli>(arrived - started_).count();
    samples.build[pairs_ - warmup] = frame->ui_timings->build_ns / 1e6;
  }
  if (phase_ == Phase::edit || ++pairs_ < warmup + rounds) return send(cx);
  if (doc.source() != original_) return fail("source bytes");
  const auto m = chart.metrics();
  std::cout << device_.adapter_name << " software=" << device_.software_adapter << " scale=" << frame->scale.value
            << " plot=" << m.width << 'x' << m.height << '\n'
            << "studio.stream input=injected physical=unverified endpoint=after_frame mode=" << mode
            << " system=" << system << " backend=" << backend << " warmup=" << warmup << " rounds=" << rounds
            << " points=" << panels.signal.signal.size() << " visible=" << m.visible
            << " uploads_including_warmup=" << m.uploads - baseline_.uploads
            << " requested_bytes=" << m.bytes - baseline_.bytes
            << " max_parsed=" << parsed_ << " max_projected=" << projected_;
  edits_.print("edit");
  undos_.print("undo");
  if (mode == "compact") {
    std::cout << " payloads=";
    for (std::size_t i = 0; i < payloads_.size(); ++i) std::cout << (i ? "," : "") << payloads_[i];
  }
  std::cout << " source=restored" << std::endl;
  return Result::passed;
}

} // namespace studio_stream
