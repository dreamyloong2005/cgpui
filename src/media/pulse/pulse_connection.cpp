#include "pulse_connection_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
#include <chrono>
#include <thread>

namespace cgpui::media::pulse {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

Connection::Connection(Api& api) : api_(api) {}

Connection::~Connection() {
  if (context_) {
    api_.context_disconnect(context_);
    api_.context_unref(context_);
  }
  if (loop_) api_.mainloop_free(loop_);
}

bool Connection::open() {
  loop_ = api_.mainloop_new();
  if (!loop_) return false;
  context_ = api_.context_new(api_.mainloop_get_api(loop_), "CGPUI");
  return context_ && api_.context_connect(context_, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) >= 0 &&
         ready(nullptr);
}

pa_context* Connection::context() const { return context_; }

bool Connection::dispatch(pa_stream* stream) {
  for (int i = 0; i < 16; ++i) {
    const auto count = api_.mainloop_iterate(loop_, 0, nullptr);
    if (count < 0) return false;
    if (!count) break;
  }
  return PA_CONTEXT_IS_GOOD(api_.context_get_state(context_)) &&
         (!stream || PA_STREAM_IS_GOOD(api_.stream_get_state(stream)));
}

bool Connection::ready(pa_stream* stream) {
  const auto until = Clock::now() + 3s;
  do {
    if (!dispatch(stream)) return false;
    if (api_.context_get_state(context_) == PA_CONTEXT_READY &&
        (!stream || api_.stream_get_state(stream) == PA_STREAM_READY)) return true;
    std::this_thread::sleep_for(1ms);
  } while (Clock::now() < until);
  return false;
}

bool Connection::wait(pa_operation* op, pa_stream* stream) {
  if (!op) return false;
  const auto until = Clock::now() + 2s;
  while (api_.operation_get_state(op) == PA_OPERATION_RUNNING) {
    if (!dispatch(stream) || Clock::now() >= until) {
      api_.operation_cancel(op);
      api_.operation_unref(op);
      return false;
    }
    if (api_.operation_get_state(op) == PA_OPERATION_RUNNING) std::this_thread::sleep_for(1ms);
  }
  const bool done = api_.operation_get_state(op) == PA_OPERATION_DONE;
  api_.operation_unref(op);
  return done;
}

} // namespace cgpui::media::pulse
#endif
