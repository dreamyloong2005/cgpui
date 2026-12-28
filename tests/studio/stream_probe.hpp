#pragma once

#include "../../examples/dock/workspace.hpp"
#include "../../examples/studio/panels.hpp"
#include "../support/native_probe_frames.hpp"
#include "cgpui/ui/observation/observer.hpp"

#include <array>
#include <chrono>
#include <string_view>

namespace studio_stream {

class Probe {
 public:
  using Result = native_probe::Result;
  lab::studio::Panels panels{lab::studio::Files{}};
  lab::dock::Workspace workspace{lab::dock::native_desktop(), &panels};
  std::unique_ptr<lab::dock::Scene> root = lab::dock::make_workspace(workspace);
  std::unique_ptr<cgpui::FrameObserver> observer;
  std::string_view backend, system, mode;
  Result step(const cgpui::ViewContext& cx);

 private:
  using Clock = std::chrono::steady_clock;
  static constexpr std::size_t warmup = 5, rounds = 30;
  static constexpr std::size_t initial = 1'000'000, batch = 4096;
  static constexpr std::string_view text = "海湾 · ";
  enum class Phase { data, stream, ready, edit, undo };
  Phase phase_ = Phase::data;
  std::size_t pairs_ = 0;
  std::string original_, prefix_, title_, edited_;
  std::uint64_t tail_ = 0;
  std::size_t parsed_ = 0, projected_ = 0;
  cgpui::FrameKey expected_;
  cgpui::RendererBackendInfo device_;
  cgpui::charts::Metrics baseline_;
  std::size_t last_bytes_ = 0;
  std::array<std::size_t, 2 * (warmup + rounds)> payloads_{};
  Clock::time_point started_;
  struct Samples {
    std::array<double, rounds> elapsed{}, build{};
    void print(std::string_view action) const;
  } edits_, undos_;
  Result fail(std::string_view reason) const;
  Result send(const cgpui::ViewContext& cx);
  bool verify(const cgpui::FrameSample& frame);
};

} // namespace studio_stream
