#include "preview_host.hpp"
#include "preview_controls.hpp"

#include "cgpui/devtools/selection.hpp"
#include "cgpui/prelude.hpp"

#include <charconv>

namespace inspector {
using namespace cgpui;
using devtools::PreviewOp;

namespace {
bool pair(std::string_view text, std::uint64_t& a, std::uint64_t& b) {
  const auto* end = text.data() + text.size();
  const auto [at, first] = std::from_chars(text.data(), end, a);
  if (first != std::errc{} || at == end || *at != ' ') return false;
  const auto [next, second] = std::from_chars(at + 1, end, b);
  return second == std::errc{} && next == end;
}
} // namespace

PreviewHost::PreviewHost(WindowRuntime& runtime, WindowRuntimeId a, WindowRuntimeId b, bool capture, bool rebuild)
    : runtime_(runtime), a_(a), b_(b),
      observer_(runtime, {.max_capture_bytes = 16 * 1024 * 1024}),
      live_(runtime.app_theme()), allow_capture_(capture), transfer_{.enabled = rebuild && !capture} {}

bool PreviewHost::busy() const { return busy_; }

void PreviewHost::start(std::string_view line) {
  if (busy_) return;
  request_ = protocol_.decode(line);
  deadline_ = Clock::now() + std::chrono::milliseconds(request_.timeout_ms);
  busy_ = true;
  started_ = false;
  requested_a_ = requested_b_ = false;
}

std::shared_ptr<const FrameSample> PreviewHost::sample(WindowRuntimeId id) {
  auto frame = observer_.latest(id);
  // A positive resize may invalidate a sample without scheduling another paint.
  // Request at most one per window per command. Admission retries belong to the runtime.
  bool& requested = id == a_ ? requested_a_ : requested_b_;
  if (!frame && !requested && observer_.status(id) == ObservationStatus::unavailable) {
    const auto* record = runtime_.window_runtime_record(id);
    if (record && record->active && record->framebuffer_size.width > 0 && record->framebuffer_size.height > 0) {
      requested = true;
      Window(runtime_, id).request_render();
    }
  }
  return frame;
}

Reply PreviewHost::finish(std::string_view status, std::string fields) {
  if (request_.op == PreviewOp::windows) startup_.cancel_pending();
  ticket_.cancel();
  ticket_ = {};
  busy_ = false;
  auto header = "CG1 " + std::to_string(request_.id) + " " + std::to_string(request_.window) +
                " " + std::to_string(request_.generation) + " " + std::string(status);
  if (!fields.empty()) header += " " + fields;
  request_ = {};
  return {std::move(header), {}};
}

std::optional<Reply> PreviewHost::poll() {
  if (!busy_) return {};
  if (!request_.error.empty()) return finish(request_.error);
  if (Clock::now() >= deadline_) return finish("timeout");
  const auto op = request_.op;
  if (op == PreviewOp::windows) return windows();
  if (op == PreviewOp::handoff) return handoff();
  if (transfer_.paused && (op == PreviewOp::act || op == PreviewOp::reload)) return finish("busy");
  const WindowRuntimeId id{request_.window};
  if ((id != a_ && id != b_) || !Window(runtime_, id).active()) return finish("missing");
  if (op == PreviewOp::capture && !allow_capture_) return finish("denied");
  if (op == PreviewOp::capture && started_) return capture();
  const auto frame = sample(id);
  if (!frame) return {};
  if (frame->key.generation != request_.generation) return finish("stale");
  const auto percent = progress_percent(*frame);
  if (!percent) return finish("schema");
  if (op == PreviewOp::capture) {
    if (frame->resource_revision != live_.revision()) return {};
    if (progress_controls(*frame)->number) return finish("denied");
    return capture();
  }
  if (op == PreviewOp::act) return act(*frame, *percent);
  if (op == PreviewOp::reload) return reload(*frame);
  std::uint64_t x = 0, y = 0;
  if (op == PreviewOp::pick || op == PreviewOp::wait) {
    if (!pair(request_.argument, x, y)) return finish("argument");
    if (op == PreviewOp::wait) {
      if (!x || y > 100) return finish("argument");
      if (frame->key.present_sequence < x || *percent != static_cast<int>(y)) return {};
    } else {
      if (x >= frame->viewport.width || y >= frame->viewport.height) return finish("outside");
      const auto hit = devtools::pick(*frame, {float(x), float(y)}, observer_, runtime_).exact;
      if (!hit) return finish("miss");
      const auto& leaf = frame->nodes[hit->index];
      const auto controls = progress_controls(*frame);
      if (&leaf != controls->slider && &leaf != controls->number) return finish("miss");
      return finish("ok", "hit=" + leaf.key + " frame=" + std::to_string(frame->key.present_sequence));
    }
  }
  if (op != PreviewOp::wait && op != PreviewOp::tree) return finish("operation");
  return finish("ok", progress_fields(*frame, *percent));
}

} // namespace inspector
