#pragma once

#include "cgpui/ui/runtime_input_state.hpp"
#include "cgpui/ui/runtime_ids.hpp"
#include "timing_internal.hpp"

#include <memory>
#include <string_view>

namespace cgpui {
namespace grid_detail { struct LayoutObserver; }
namespace flex_detail { struct LayoutObserver; }
class ElementTree;
class StaticElementTreeView;
class Renderer;
class RenderFrame;
class PaintList;
struct AsyncInvalidation;

namespace detail {
class DispatchScope;
struct AsyncStamp {
  std::uint64_t epoch = 0, invocation = 0;
};
struct DispatchConfig {
  std::size_t limit = 0;
  std::uint64_t epoch = 0;
};

// Only the optional observer knows how to traverse and copy elements. Borrowed
// data is consumed synchronously before paint, never saved by the runtime.
struct ObservationSource {
  Size viewport;
  DpiScale scale;
  ViewInputState input;
  const Renderer& renderer;
  const ElementTree* tree;
  const StaticElementTreeView* static_tree;
  const Element* root = nullptr;
};

struct FrameTransaction {
  UiClock timing;
  grid_detail::LayoutObserver* grid_observer = nullptr;
  flex_detail::LayoutObserver* flex_observer = nullptr;
  virtual ~FrameTransaction() = default;
  virtual void stage(const ObservationSource& source) = 0;
  virtual void not_ready() = 0;
  virtual void begin_paint(PaintList& list) = 0;
  virtual void before_present(RenderFrame& frame, PaintList& list) = 0;
  virtual void after_present(const Renderer& renderer) = 0;
  virtual void publish(const FrameStatistics& statistics) = 0;
};

struct FrameSink {
  // A transaction may keep the sink alive past observer detachment.
  bool attached = true;
  virtual ~FrameSink() = default;
  virtual AsyncStamp async_stamp() noexcept = 0;
  virtual void invalidate(std::uint64_t epoch, AsyncInvalidation record) noexcept = 0;
  virtual DispatchConfig dispatch_config(WindowRuntimeId window) const = 0;
  virtual std::unique_ptr<FrameTransaction> begin(WindowRuntimeId window) = 0;
  virtual void tag(WindowRuntimeId window, ElementId element, std::string_view key) = 0;
  virtual void resize(WindowRuntimeId window) = 0;
  virtual void close(WindowRuntimeId window) = 0;
  virtual void reset() = 0;
};
} // namespace detail
} // namespace cgpui
