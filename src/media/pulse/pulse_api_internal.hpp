#pragma once

#if defined(__linux__) && __has_include(<pulse/pulseaudio.h>)
#define CGPUI_HAS_PULSE_HEADER
#include <dlfcn.h>
#include <pulse/pulseaudio.h>
#include <pulse/utf8.h>

namespace cgpui::media::pulse {

// Use the system ABI declarations, but don't force the loader to resolve
// PulseAudio for users who never open an output (including silent video).
struct Api {
  Api() = default;
  Api(const Api&) = delete;
  Api& operator=(const Api&) = delete;
  ~Api();
  bool load_common();
  bool load_playback(bool pinned);

  template<class F>
  bool bind(F& function, const char* name) const {
    function = reinterpret_cast<F>(dlsym(library, name));
    return function != nullptr;
  }

  void* library = nullptr;
  decltype(&pa_mainloop_new) mainloop_new = nullptr;
  decltype(&pa_mainloop_free) mainloop_free = nullptr;
  decltype(&pa_mainloop_get_api) mainloop_get_api = nullptr;
  decltype(&pa_mainloop_iterate) mainloop_iterate = nullptr;
  decltype(&pa_context_new) context_new = nullptr;
  decltype(&pa_context_connect) context_connect = nullptr;
  decltype(&pa_context_get_state) context_get_state = nullptr;
  decltype(&pa_context_disconnect) context_disconnect = nullptr;
  decltype(&pa_context_unref) context_unref = nullptr;
  decltype(&pa_utf8_valid) utf8_valid = nullptr;
  decltype(&pa_stream_new) stream_new = nullptr;
  decltype(&pa_stream_connect_playback) stream_connect_playback = nullptr;
  decltype(&pa_stream_get_state) stream_get_state = nullptr;
  decltype(&pa_stream_get_device_name) stream_get_device_name = nullptr;
  decltype(&pa_stream_disconnect) stream_disconnect = nullptr;
  decltype(&pa_stream_unref) stream_unref = nullptr;
  decltype(&pa_stream_cork) stream_cork = nullptr;
  decltype(&pa_stream_update_timing_info) stream_update_timing_info = nullptr;
  decltype(&pa_stream_get_timing_info) stream_get_timing_info = nullptr;
  decltype(&pa_stream_writable_size) stream_writable_size = nullptr;
  decltype(&pa_stream_write) stream_write = nullptr;
  decltype(&pa_stream_set_underflow_callback) stream_set_underflow_callback = nullptr;
  decltype(&pa_operation_cancel) operation_cancel = nullptr;
  decltype(&pa_operation_get_state) operation_get_state = nullptr;
  decltype(&pa_operation_unref) operation_unref = nullptr;
};

} // namespace cgpui::media::pulse
#endif
