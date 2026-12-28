#include "pulse_output_internal.hpp"

#ifdef CGPUI_HAS_PULSE_HEADER
#include <cmath>

namespace cgpui::media::pulse {

Output::~Output() { disconnect(); }

bool Output::selected() const {
  if (sink_.empty()) return true;
  const auto* actual = api_.stream_get_device_name(stream_);
  return actual && sink_ == actual;
}

bool Output::dispatch() { return client_.dispatch(stream_) && selected(); }

void Output::completed(pa_stream*, int success, void* self) {
  static_cast<Output*>(self)->success_ = success != 0;
}

bool Output::wait(pa_operation* op) {
  success_ = false;
  return client_.wait(op, stream_) && success_ && selected();
}

Result<void> Output::open(Format format, std::string_view id) {
  if (format.channels < 1 || format.channels > 2 || format.sample_rate < 8000 || format.sample_rate > 192000)
    return std::unexpected(Error::unsupported);
  if (!api_.load_playback(!id.empty())) return std::unexpected(Error::unavailable);
  if (!id.empty()) {
    sink_ = id;
    if (!api_.utf8_valid(sink_.c_str())) return std::unexpected(Error::unsupported);
  }
  if (!client_.open()) return std::unexpected(Error::unavailable);
  format_ = format;
  rate_ = format.sample_rate;
  return reset();
}

void Output::disconnect() {
  if (timing_) {
    api_.operation_cancel(timing_);
    api_.operation_unref(timing_);
    timing_ = nullptr;
  }
  if (stream_) {
    api_.stream_disconnect(stream_);
    api_.stream_unref(stream_);
    stream_ = nullptr;
  }
  running_ = false;
}

bool Output::connect() {
  disconnect();
  origin_ = written_ = clock_.played;
  const auto frame = 2 * format_.channels;
  const pa_sample_spec spec{PA_SAMPLE_S16NE, rate_, static_cast<std::uint8_t>(format_.channels)};
  stream_ = api_.stream_new(client_.context(), "Media", &spec, nullptr);
  // Request 25 ms at the actual stream rate, not a total sink latency.
  // Some sinks advance read_index in whole target-length strides. A long
  // server queue can hide several video frames on each clock observation.
  // Nonzero prebuf stops the cursor when the server runs out of PCM.
  const pa_buffer_attr attr{UINT32_MAX, (rate_ / 40) * frame, frame, (rate_ / 250) * frame, UINT32_MAX};
  if (!stream_) return false;
  // Delivered by dispatch() on this worker. A deliberate drain after the
  // final write is not starvation, even if PulseAudio reports underflow.
  api_.stream_set_underflow_callback(stream_, [](pa_stream* stream, void* owner) {
    auto& out = *static_cast<Output*>(owner);
    if (stream == out.stream_ && out.running_ && out.written_ < out.clock_.submitted)
      ++*out.clock_.output_starvations;
  }, this);
  const auto* target = sink_.empty() ? nullptr : sink_.c_str();
  const auto flags = target ? static_cast<pa_stream_flags_t>(PA_STREAM_START_CORKED | PA_STREAM_DONT_MOVE)
                            : PA_STREAM_START_CORKED;
  // Also reject aliases or fallback routing before the first PCM write.
  if (api_.stream_connect_playback(stream_, target, &attr, flags, nullptr, nullptr) >= 0 &&
      client_.ready(stream_) && selected()) return true;
  disconnect();
  return false;
}

Result<void> Output::reset() {
  queue_ = {};
  clock_ = {};
  clock_.output_starvations = 0;
  first_ = 0;
  if (!connect()) return std::unexpected(Error::unavailable);
  return {};
}

bool Output::supports_rate() const { return true; }

Result<void> Output::rate(float multiplier) {
  if (!std::isfinite(multiplier) || multiplier < min_playback_rate || multiplier > max_playback_rate)
    return std::unexpected(Error::unsupported);
  const auto next = static_cast<std::uint32_t>(std::lround(format_.sample_rate * multiplier));
  if (next > PA_RATE_MAX) return std::unexpected(Error::unsupported);
  if (!stream_) return std::unexpected(Error::unavailable);
  if (next == rate_) return {};
  // A live rate update leaves the byte queue sized for the old rate.
  // At 2x this can starve the sink on every server processing quantum.
  rate_ = next;
  return requeue();
}

} // namespace cgpui::media::pulse
#endif

namespace cgpui::media {

Result<std::unique_ptr<AudioOutput>> pulse::make_output(Format format, std::string_view id) try {
#ifdef CGPUI_HAS_PULSE_HEADER
  auto out = std::make_unique<Output>();
  if (auto ok = out->open(format, id); !ok) return std::unexpected(ok.error());
  return out;
#else
  (void)format;
  (void)id;
  return std::unexpected(Error::unavailable);
#endif
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

Result<std::unique_ptr<AudioOutput>> open_pulse(Format format) { return pulse::make_output(format, {}); }

} // namespace cgpui::media
