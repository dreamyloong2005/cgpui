#pragma once

#include "cgpui/ui/runtime_ids.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace cgpui {
class PaintList;
class WindowRuntime;

// UI-thread experiment. A ticket is a value, never a reference into a window
// or the optional history: view and presentation callbacks can reenter.
struct RuntimePaintReservation {
  struct Ticket {
    WindowRuntimeId window;
    std::uint64_t revision = 0;
    std::size_t commands = 0;
  };

  static void configure(WindowRuntime& runtime, std::size_t bytes);
  static bool apply(PaintList& list, std::size_t commands) noexcept;
  [[nodiscard]] static std::size_t capacity(const PaintList& list);
  void set_budget(std::size_t bytes);
  void reset();
  [[nodiscard]] Ticket begin(WindowRuntimeId window) const;
  void publish(Ticket ticket, std::size_t commands);

 private:
  struct History {
    std::size_t limit = 0;
    std::array<Ticket, 8> slots{};
  };
  std::unique_ptr<History> history_;
  std::uint64_t revision_ = 0;
};

} // namespace cgpui
