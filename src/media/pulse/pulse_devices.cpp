#include "pulse_output_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
#include <cstring>
#include <utility>

namespace cgpui::media::pulse {
namespace {

// Sink metadata belongs to the server and only lives for the callback.
// This is an introspection reply on our own mainloop, not an audio callback.
struct Snapshot {
  const Api& api;
  std::vector<OutputDevice> devices{};
  std::optional<Error> error{};
  bool complete = false;

  void append(const pa_sink_info* info) {
    if (!info || !info->name || !*info->name) {
      error = Error::corrupt;
      return;
    }
    const auto* id = info->name;
    const auto* label = info->description && *info->description ? info->description : id;
    constexpr std::size_t label_limit = 4096;
    if (devices.size() >= output_device_limit ||
        strnlen(id, output_device_id_limit + 1) > output_device_id_limit ||
        strnlen(label, label_limit + 1) > label_limit) {
      error = Error::limit;
      return;
    }
    if (!api.utf8_valid(id) || !api.utf8_valid(label)) {
      error = Error::corrupt;
      return;
    }
    for (const auto& device : devices) {
      if (device.id == id) {
        error = Error::corrupt;
        return;
      }
    }
    devices.push_back({id, label});
  }
};

void receive(pa_context*, const pa_sink_info* info, int end, void* userdata) noexcept {
  auto& list = *static_cast<Snapshot*>(userdata);
  if (list.error) return;
  if (end || list.complete) {
    if (end < 0 || list.complete) list.error = Error::unavailable;
    else list.complete = true;
    return;
  }
  try {
    list.append(info);
  } catch (const std::bad_alloc&) {
    list.error = Error::limit;
  } catch (...) {
    list.error = Error::unavailable;
  }
}

} // namespace
} // namespace cgpui::media::pulse
#endif

namespace cgpui::media {

Result<std::vector<OutputDevice>> pulse_devices() {
#ifdef CGPUI_HAS_PULSE_HEADER
  pulse::Api api;
  decltype(&pa_context_get_sink_info_list) context_get_sink_info_list = nullptr;
  if (!api.load_common() || !api.bind(api.utf8_valid, "pa_utf8_valid") ||
      !api.bind(context_get_sink_info_list, "pa_context_get_sink_info_list"))
    return std::unexpected(Error::unavailable);
  pulse::Snapshot list{api};
  pulse::Connection client(api);
  if (!client.open()) return std::unexpected(Error::unavailable);
  auto* op = context_get_sink_info_list(client.context(), pulse::receive, &list);
  if (!client.wait(op, nullptr)) return std::unexpected(Error::unavailable);
  if (list.error) return std::unexpected(*list.error);
  if (!list.complete) return std::unexpected(Error::unavailable);
  return std::move(list.devices);
#else
  return std::unexpected(Error::unavailable);
#endif
}

Result<std::unique_ptr<AudioOutput>> open_pulse_device(Format format, std::string_view id) {
  if (id.empty() || id.size() > output_device_id_limit || id.contains('\0')) return std::unexpected(Error::unsupported);
  return pulse::make_output(format, id);
}

} // namespace cgpui::media
