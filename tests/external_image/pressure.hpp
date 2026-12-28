#pragma once

#include "probe.hpp"

#include <array>

namespace lab::external {

enum class PressureMode { inline_record, queue, reuse };

struct PressureSample {
  using Times = std::array<std::uint64_t, 4>;
  Times ui{}, submit{}, present{};
  std::uint64_t producer{}, ready{}, host{};
  unsigned live = 0;
  bool blocked = false;
};

bool pressure_cycle(Scenario& scene, PressureMode mode, const std::shared_ptr<Counts>& counts,
                    unsigned number, bool capture, PressureSample& sample);
bool pressure_run(cgpui::Renderer& renderer, PressureMode mode, const cgpui::RendererBackendInfo& info);
bool retention_run(std::unique_ptr<cgpui::Renderer>& renderer, PressureMode mode,
                   const cgpui::RendererBackendInfo& info);
bool pressure_memory(std::string_view stage, unsigned cycle, const cgpui::RendererBackendInfo& info);

} // namespace lab::external
