#pragma once

#include "cgpui/media/output.hpp"
#include "cgpui/ui/async_io_hook.hpp"

#include <functional>
#include <mutex>
#include <thread>

namespace lab::media {

using DeviceList = cgpui::media::Result<std::vector<cgpui::media::OutputDevice>>;
using NamedOutput = std::function<cgpui::media::Result<std::unique_ptr<cgpui::media::AudioOutput>>(
    cgpui::media::Format, std::string_view)>;

struct OutputSource {
  std::function<cgpui::media::Result<std::unique_ptr<cgpui::media::OutputWatch>>()> subscribe;
  std::function<DeviceList()> enumerate;
  NamedOutput open;
};

// One owner thread for the subscription and snapshots. Only the UI thread
// invokes apply, including when the paused player has no refresh timer.
class OutputMonitor final : public std::enable_shared_from_this<OutputMonitor> {
 public:
  OutputMonitor(OutputSource source, std::function<bool(DeviceList)> apply);
  ~OutputMonitor();
  void start(const cgpui::WindowRuntimeContext& cx);

 private:
  cgpui::AsyncIoHook arm(const cgpui::WindowRuntimeContext& cx);
  void receive(const cgpui::WindowRuntimeContext& cx);
  void publish(DeviceList list);
  void run(std::stop_token stop);

  OutputSource source_;
  std::function<bool(DeviceList)> apply_;
  std::mutex mutex_;
  std::optional<DeviceList> pending_;
  cgpui::AsyncIoHook hook_;
  std::jthread worker_;
};

} // namespace lab::media
