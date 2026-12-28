#pragma once

#include "cgpui/devtools/live_config.hpp"

#include <array>
#include <cstdint>
#include <deque>

namespace cgpui { class WindowRuntime; class FrameObserver; }

namespace inspector {
class LiveProgress;
enum class EditAction { previous, next, undo, reset, export_diff };

// The inspector owns only six registered values, never a View or an editable
// copy of the watched document. History belongs to one accepted source.
class ProgressEdits {
 public:
  void bind(const LiveProgress& live);
  [[nodiscard]] bool change(std::size_t row, EditAction action);
  void publish(LiveProgress& live, cgpui::WindowRuntime& runtime, cgpui::FrameObserver& observer) const;
  [[nodiscard]] bool available(std::size_t row) const;
  [[nodiscard]] bool changed(std::size_t row) const;
  [[nodiscard]] bool can_undo() const;
  [[nodiscard]] bool dirty() const;
  [[nodiscard]] std::string value(std::size_t row) const;
  [[nodiscard]] std::optional<cgpui::Color> swatch(std::size_t row) const;
  [[nodiscard]] std::string diff() const;

 private:
  struct Values {
    std::array<cgpui::devtools::LiveRgb, 3> colors{{{0, 255, 0}, {0, 0, 255}, {20, 26, 40}}};
    float gap = 10, width = 200;
    bool visible = true;
    friend bool operator==(const Values&, const Values&) = default;
  };
  Values source_, current_;
  std::deque<Values> undo_;
  std::uint64_t revision_ = 0;
  bool slider_ = true;
};
} // namespace inspector
