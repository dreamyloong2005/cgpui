#pragma once

#include "queue_writer.hpp"

#include <semaphore>
#include <thread>

namespace lab::external {

// Owned by the device cache. A pending gate must not outlive its device.
struct Gate {
  std::shared_ptr<Writer> writer;
  bool start();
  bool open();
  ~Gate();

 private:
  std::binary_semaphore stop{0};
  std::thread watchdog;
};

struct Channel {
  Source source;
  std::weak_ptr<Gate> gate;
  std::weak_ptr<Writer> lease;
  bool handoff = false;
  bool fresh_dx12_queue = false; // Explicit per-publication churn control.
};

[[nodiscard]] cgpui::NativePass::Handle attach(cgpui::RendererBackend backend,
                                              const std::shared_ptr<Channel>& channel);

} // namespace lab::external
