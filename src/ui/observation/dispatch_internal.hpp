#pragma once

#include "sink_internal.hpp"
#include "cgpui/ui/observation/dispatch.hpp"

namespace cgpui::detail {

// Each native event shadows any outer trace, including an excluded tool window,
// redraw or lifecycle notification. Never keep a session alive across user code.
class DispatchScope {
 public:
  DispatchScope(DispatchScope*& slot, const std::weak_ptr<FrameSink>& sink, WindowRuntimeId window);
  ~DispatchScope();
  DispatchScope(const DispatchScope&) = delete;
  DispatchScope& operator=(const DispatchScope&) = delete;

  void request(WindowRuntimeId window, DispatchInvalidation kind);
  void expect_elements(std::size_t depth);
  void append(DispatchStep step);
  [[nodiscard]] std::shared_ptr<const DispatchTrace> read(
      const WindowRuntimeContext& context, const FrameSink& sink) const;

 private:
  friend class DispatchReport;
  friend class DispatchCall;
  DispatchScope*& slot_;
  DispatchScope* parent_;
  WindowRuntimeId window_;
  DispatchConfig config_;
  std::size_t hint_ = 0;
  std::weak_ptr<FrameSink> sink_;
  std::shared_ptr<DispatchTrace> trace_;
  DispatchInvalidation strongest_ = DispatchInvalidation::none;
  DispatchInvalidation* handler_ = nullptr;
  const WindowRuntimeContext* callback_ = nullptr;
  bool sealed_ = false;
};

class DispatchReport {
 public:
  DispatchReport(DispatchScope* scope, const WindowRuntimeContext& context);
  ~DispatchReport();
  DispatchReport(const DispatchReport&) = delete;
  DispatchReport& operator=(const DispatchReport&) = delete;
 private:
  DispatchScope* scope_;
};

} // namespace cgpui::detail
