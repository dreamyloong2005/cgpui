#pragma once

#include "cgpui/renderer/native_pass.hpp"

#include <atomic>
#include <memory>

namespace cgpui {

struct ExternalImageDescriptor {
  std::uint32_t width = 0, height = 0;
  ImageFormat format = ImageFormat::rgba8_unorm;
};

// pending/closed: no resource; composite transparent this frame.
// ready: provide either completed or one backend-native completion point.
// Set a CPU signal once, with release ordering, AFTER the GPU has finished
// all writes and visibility transitions. Keep unfinished work independently
// of this lease. A pending point is polled; it never stalls the UI queue.
// record: invoke produce once during recording on the current graphics stream.
enum class ExternalImageStatus { pending, closed, ready, record };

// One fresh signal per publication. Never reset or reuse a published signal.
using ExternalImageCompletion = std::shared_ptr<const std::atomic_bool>;

// All acquire callbacks receive a temporary cache slot for this pass and
// device. A pointer replacement is published only on successful submission;
// in-place mutations are NOT rolled back. Never retain the slot address.
// The slot can be evicted on hide. A submitted image must own its lease
// independently of the cache, including when a provider closes.

} // namespace cgpui
