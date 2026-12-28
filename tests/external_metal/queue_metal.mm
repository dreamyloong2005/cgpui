#include "../external_image/queue_writer.hpp"

#import <Metal/Metal.h>

#include <chrono>
#include <thread>

namespace lab::external {
namespace {
using namespace cgpui;

class MetalWriter final : public Writer {
 public:
  ~MetalWriter() override {
    // An early probe failure must not strand a submitted producer. The
    // command buffer retains its resources independently of this writer.
    if (submitted_) unblock();
  }

  bool prepare(const MetalImageRequest& request, Source& source, MetalExternalImage& image) {
    const auto upload = acquire_metal(request, &source);
    if (!upload.texture || !upload.lease || !upload.produce) return false;
    lease_ = upload.lease;
    id<MTLDevice> device = (__bridge id<MTLDevice>)request.device;
    queue_ = [device newCommandQueue];
    commands_ = [queue_ commandBuffer];
    gate_ = [device newSharedEvent];
    done_ = [device newSharedEvent];
    if (!commands_ || !gate_ || !done_ || gate_ == done_ || gate_.signaledValue || done_.signaledValue) return false;
    [commands_ encodeWaitForEvent:gate_ value:1];
    upload.produce((__bridge void*)commands_, lease_.get());
    [commands_ encodeSignalEvent:done_ value:1];
    image = {.status = ExternalImageStatus::ready, .texture = upload.texture,
             .event = (__bridge void*)done_, .value = 1};
    return !source.counts->errors;
  }

  bool submit() noexcept override {
    if (submitted_) return false;
    submitted_ = true;
    [commands_ commit];
    return pending();
  }

  bool pending() const noexcept override {
    const auto status = commands_.status;
    return submitted_ && !opened_.test() && gate_.signaledValue == 0 && done_.signaledValue == 0 &&
           (status == MTLCommandBufferStatusCommitted || status == MTLCommandBufferStatusScheduled);
  }

  bool unblock() noexcept override {
    // Race the watchdog only on the *start* gate. No CPU signal can ever
    // make the consumer's completion point ready.
    if (opened_.test_and_set()) return false;
    @autoreleasepool {
      gate_.signaledValue = 1;
    }
    return true;
  }

  bool finish() noexcept override {
    using namespace std::chrono_literals;
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (commands_.status < MTLCommandBufferStatusCompleted && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(2ms);
    return commands_.status == MTLCommandBufferStatusCompleted && done_.signaledValue == 1;
  }

 private:
  std::shared_ptr<void> lease_;
  __strong id<MTLCommandQueue> queue_ = nil;
  __strong id<MTLCommandBuffer> commands_ = nil;
  __strong id<MTLSharedEvent> gate_ = nil, done_ = nil;
  bool submitted_ = false;
  std::atomic_flag opened_{};
};
} // namespace

std::shared_ptr<Writer> queue_metal(const cgpui::MetalImageRequest& request, Source& source,
                                    cgpui::MetalExternalImage& image) noexcept {
  try {
    auto writer = std::make_shared<MetalWriter>();
    if (writer->prepare(request, source, image)) {
      image.lease = writer;
      return writer;
    }
  } catch (...) {
    // Fail the probe if the independent producer could not be created.
  }
  ++source.counts->errors;
  return {};
}

} // namespace lab::external
