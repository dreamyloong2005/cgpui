#pragma once

#include "pulse_api_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
namespace cgpui::media::pulse {

// A single worker owns the mainloop, context and every dispatched callback.
// The loaded functions must outlive the context.
class Connection {
 public:
  explicit Connection(Api& api);
  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  ~Connection();

  bool open();
  pa_context* context() const;
  pa_mainloop* mainloop() const { return loop_; }
  bool dispatch(pa_stream* stream);
  bool ready(pa_stream* stream);
  bool wait(pa_operation* operation, pa_stream* stream);

 private:
  Api& api_;
  pa_mainloop* loop_ = nullptr;
  pa_context* context_ = nullptr;
};

} // namespace cgpui::media::pulse
#endif
