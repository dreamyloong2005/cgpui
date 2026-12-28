#include "playback.hpp"

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#ifdef _WIN32
#include "cgpui/media/mf.hpp"
#include "cgpui/media/xaudio.hpp"
#elif defined(__linux__) && !defined(__ANDROID__)
#include "cgpui/media/mjpeg.hpp"
#include "cgpui/media/pulse.hpp"
#elif defined(__APPLE__) && TARGET_OS_OSX
#include "cgpui/media/coreaudio.hpp"
#include "cgpui/media/mjpeg.hpp"
#endif

#include <utility>

namespace lab::studio {
namespace {
using cgpui::media::AudioOutput;
using cgpui::media::Format;
using cgpui::media::OpenOutput;
using cgpui::media::OutputStatus;
using cgpui::media::Result;

// Gain is fixed at the output boundary even if a future UI path bypasses
// the disabled player controls. Keep real PCM consumption as the clock.
class SilentOutput final : public AudioOutput {
 public:
  explicit SilentOutput(std::unique_ptr<AudioOutput> device) : device_(std::move(device)) {}

  Result<void> reset() override {
    if (auto ok = device_->reset(); !ok) return ok;
    return device_->gain(0);
  }
  Result<void> submit(std::vector<std::int16_t> pcm) override { return device_->submit(std::move(pcm)); }
  Result<void> running(bool enabled) override { return device_->running(enabled); }
  Result<void> gain(float) override { return device_->gain(0); }
  bool supports_rate() const override { return device_->supports_rate(); }
  Result<void> rate(float multiplier) override { return device_->rate(multiplier); }
  Result<OutputStatus> status() override { return device_->status(); }

 private:
  std::unique_ptr<AudioOutput> device_;
};

OpenOutput silent(OpenOutput factory) {
  if (!factory) return {};
  return [factory = std::move(factory)](Format format) -> Result<std::unique_ptr<AudioOutput>> {
    auto device = factory(format);
    if (!device || !*device) return device;
    if (auto ok = (*device)->gain(0); !ok) return std::unexpected(ok.error());
    return std::make_unique<SilentOutput>(std::move(*device));
  };
}
} // namespace

Playback::Playback(std::filesystem::path file)
#ifdef _WIN32
    : Playback(std::move(file), cgpui::media::open_mf, cgpui::media::open_xaudio) {}
#elif defined(__linux__) && !defined(__ANDROID__)
    : Playback(std::move(file), cgpui::media::open_avi_mjpeg, cgpui::media::open_pulse) {}
#elif defined(__APPLE__) && TARGET_OS_OSX
    : Playback(std::move(file), cgpui::media::open_avi_mjpeg, cgpui::media::open_coreaudio) {}
#else
    : Playback(std::move(file), {}, {}) {}
#endif

Playback::Playback(std::filesystem::path file, cgpui::media::OpenDecoder decoder, cgpui::media::OpenOutput output)
    : file_(std::move(file)), decoder_(std::move(decoder)), output_(silent(std::move(output))) {}

} // namespace lab::studio
