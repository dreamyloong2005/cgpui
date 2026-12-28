#pragma once

#include "cgpui/devtools/live_file.hpp"
#include "cgpui/renderer/effect_program.hpp"
#include "cgpui/ui/observation/observer.hpp"

namespace inspector {

enum class Commit { stale, rejected, unchanged, applied };

// One instance per preview runtime. The C++ view continues to own interaction state.
class LiveProgress {
 public:
  explicit LiveProgress(const cgpui::Theme& original);
  [[nodiscard]] static cgpui::devtools::LiveSchema schema();
  [[nodiscard]] Commit apply(cgpui::WindowRuntime& runtime, cgpui::FrameObserver& observer,
                             cgpui::devtools::LiveUpdate update, cgpui::EffectHandle candidate = {});
  [[nodiscard]] const cgpui::EffectHandle& effect() const;
  [[nodiscard]] std::uint64_t revision() const;
  [[nodiscard]] const std::optional<cgpui::devtools::LiveError>& error() const;

 private:
  friend class ProgressEdits;
  void install(cgpui::WindowRuntime& runtime, cgpui::FrameObserver& observer,
               const cgpui::devtools::LivePatch& patch, cgpui::EffectHandle candidate = {});
  cgpui::Theme original_;
  cgpui::devtools::LivePatch active_;
  cgpui::EffectHandle effect_;
  std::optional<cgpui::devtools::LiveError> error_;
  std::uint64_t newest_ = 0;
  std::uint64_t revision_ = 0;
};

} // namespace inspector
