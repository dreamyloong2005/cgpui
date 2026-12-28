#pragma once

#include "cgpui/renderer/renderer_frame.hpp"
#include "cgpui/ui/render.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <locale>
#ifdef CGPUI_PREVIEW_SUBMIT_TRACE
#include "preview_submit_trace.hpp"
#endif

namespace reload_trace {
namespace detail {
using Clock = std::chrono::steady_clock;

struct Window {
  std::uint64_t count{}, callback_ns{};
#ifdef CGPUI_PREVIEW_SUBMIT_TRACE
  submit_trace::Sample submit{};
#endif
  cgpui::RendererFrameTimings timings{};
};

struct Request {
  std::uint64_t id{}, polls{}, first_poll_ns{}, host_ns{};
  std::array<Window, 2> windows{};
};

// The instrumented host is single-threaded and processes one request at a
// time. Never retain a context, renderer pointer, request text or reply.
inline std::array<Request, 4096> rows{};
inline std::size_t used{};
inline Request* current{};
inline Clock::time_point started{};
inline bool invalid{};

inline std::uint64_t elapsed() noexcept {
  const auto span = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - started);
  return static_cast<std::uint64_t>(span.count());
}
} // namespace detail

inline void reject() noexcept { detail::invalid = true; }

inline void begin() noexcept {
  if (detail::current || detail::used == detail::rows.size()) return reject();
#ifdef CGPUI_PREVIEW_SUBMIT_TRACE
  submit_trace::take(); // Discard any frames outside the request.
#endif
  detail::started = detail::Clock::now();
  detail::current = &detail::rows[detail::used++];
  detail::current->id = detail::used + 1; // CG1 request 1 is the untraced handshake.
}

inline void frame(const cgpui::ViewContext& context, bool secondary) noexcept {
  if (!detail::current) return;
  auto& window = detail::current->windows[secondary ? 1 : 0];
#ifdef CGPUI_PREVIEW_SUBMIT_TRACE
  const auto sample = submit_trace::take();
  if (!sample.wall) reject();
  if (!window.count) window.submit = sample;
#endif
  if (++window.count != 1) return;
  window.callback_ns = detail::elapsed();
  try {
    const auto* record = context.runtime.window_runtime_record(context.window_runtime_id);
    if (!record || !record->renderer) return;
    if (const auto* snapshot = record->renderer->last_frame_diagnostic_snapshot())
      window.timings = snapshot->timings;
  } catch (...) {
    // A counted frame with zero timings fails validation in the reader.
  }
}

inline void polled(bool ready) noexcept {
  auto* row = detail::current;
  if (!row) return;
  const auto elapsed = detail::elapsed();
  if (++row->polls == 1) row->first_poll_ns = elapsed;
  if (ready) {
    row->host_ns = elapsed;
    detail::current = nullptr;
  }
}

// Only called after the event loop exits, in the probe's fresh directory.
inline bool save() noexcept {
  if (detail::invalid || detail::current || !detail::used) return false;
  try {
    std::ofstream out("reload.trace", std::ios::binary | std::ios::noreplace);
    if (!out) return false;
    out.imbue(std::locale::classic());
    for (std::size_t i = 0; i < detail::used; ++i) {
      const auto& row = detail::rows[i];
      out << row.id << ' ' << row.polls << ' ' << row.first_poll_ns << ' ' << row.host_ns;
      for (const auto& window : row.windows) {
        const auto& t = window.timings;
        out << ' ' << window.count << ' ' << window.callback_ns << ' ' << t.total_nanoseconds
            << ' ' << t.pacing_wait_nanoseconds << ' ' << t.resource_preparation_nanoseconds
            << ' ' << t.image_acquisition_nanoseconds << ' ' << t.command_recording_nanoseconds
            << ' ' << t.queue_submission_nanoseconds << ' ' << t.presentation_nanoseconds;
      }
#ifdef CGPUI_PREVIEW_SUBMIT_TRACE
      for (const auto& window : row.windows) window.submit.write(out);
#endif
      out << '\n';
    }
    out.close();
    return out.good();
  } catch (...) {
    return false;
  }
}

} // namespace reload_trace
