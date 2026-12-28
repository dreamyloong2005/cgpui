#include "pulse_api_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
namespace cgpui::media::pulse {

Api::~Api() {
  if (library) dlclose(library);
}

bool Api::load_common() {
  library = dlopen("libpulse.so.0", RTLD_NOW | RTLD_LOCAL);
  if (!library) return false;
  return
      bind(mainloop_new, "pa_mainloop_new") &&
      bind(mainloop_free, "pa_mainloop_free") &&
      bind(mainloop_get_api, "pa_mainloop_get_api") &&
      bind(mainloop_iterate, "pa_mainloop_iterate") &&
      bind(context_new, "pa_context_new") &&
      bind(context_connect, "pa_context_connect") &&
      bind(context_get_state, "pa_context_get_state") &&
      bind(context_disconnect, "pa_context_disconnect") &&
      bind(context_unref, "pa_context_unref") &&
      bind(operation_cancel, "pa_operation_cancel") &&
      bind(operation_get_state, "pa_operation_get_state") &&
      bind(operation_unref, "pa_operation_unref");
}

bool Api::load_playback(bool pinned) {
  if (!load_common()) return false;
  if (pinned && (!bind(utf8_valid, "pa_utf8_valid") ||
                 !bind(stream_get_device_name, "pa_stream_get_device_name"))) return false;
  return
      bind(stream_new, "pa_stream_new") &&
      bind(stream_connect_playback, "pa_stream_connect_playback") &&
      bind(stream_get_state, "pa_stream_get_state") &&
      bind(stream_disconnect, "pa_stream_disconnect") &&
      bind(stream_unref, "pa_stream_unref") &&
      bind(stream_cork, "pa_stream_cork") &&
      bind(stream_update_timing_info, "pa_stream_update_timing_info") &&
      bind(stream_get_timing_info, "pa_stream_get_timing_info") &&
      bind(stream_writable_size, "pa_stream_writable_size") &&
      bind(stream_write, "pa_stream_write") &&
      bind(stream_set_underflow_callback, "pa_stream_set_underflow_callback");
}

} // namespace cgpui::media::pulse
#endif
