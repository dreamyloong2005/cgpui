#pragma once

#include "cgpui/media/pulse.hpp"
#include "pulse_connection_internal.hpp"

namespace cgpui::media::pulse {
Result<std::unique_ptr<AudioOutput>> make_output(Format format, std::string_view id);
} // namespace cgpui::media::pulse

#ifdef CGPUI_HAS_PULSE_HEADER
#include <array>
#include <chrono>
#include <string>

namespace cgpui::media::pulse {

class Output final : public AudioOutput {
 public:
  ~Output() override;
  Result<void> open(Format format, std::string_view id);
  Result<void> reset() override;
  Result<void> submit(std::vector<std::int16_t> pcm) override;
  Result<void> running(bool enabled) override;
  Result<void> gain(float volume) override;
  bool supports_rate() const override;
  Result<void> rate(float multiplier) override;
  Result<OutputStatus> status() override;

 private:
  struct Packet {
    std::vector<std::int16_t> pcm;
    std::uint64_t begin = 0, end = 0;
  };

  bool dispatch();
  bool selected() const;
  bool wait(pa_operation* operation);
  bool connect();
  Result<void> requeue();
  void disconnect();
  bool push();
  bool refresh();
  void consume();
  static void completed(pa_stream*, int success, void* self);

  Api api_;
  Connection client_{api_};
  std::string sink_;
  pa_stream* stream_ = nullptr;
  pa_operation* timing_ = nullptr;
  Format format_{};
  bool success_ = false, running_ = false;
  float gain_ = 1;
  std::uint32_t rate_ = 0;
  OutputStatus clock_{};
  std::chrono::steady_clock::time_point stalled_since_{};
  std::uint64_t written_ = 0, origin_ = 0;
  std::array<Packet, output_slots> queue_{};
  std::size_t first_ = 0;
  std::array<std::int16_t, 4096> samples_{};
};

} // namespace cgpui::media::pulse
#endif
