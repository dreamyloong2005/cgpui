#pragma once

#include <cstdint>
#include <memory>

namespace replacement {
// All C++ objects below live exclusively in the host. Only a single integer
// argument and result cross the registered Progress boundary.
using Step = std::int32_t (*)(std::int32_t) noexcept;
inline constexpr std::uint32_t progress_abi = 1;
struct Logic {
  std::uint32_t abi;
  std::uint32_t revision;
  Step next;
  std::shared_ptr<const void> image{};
};

enum class Result { installed, incompatible, stale, busy };
struct State;

// Reserve *before* scheduling asynchronous work; keep the lease through the
// final callback. Neither a raw function address nor the image escapes it.
class Lease {
 public:
  Lease(Lease&&) noexcept;
  ~Lease();
  [[nodiscard]] std::int32_t next(std::int32_t percent) const;

 private:
  friend class Slot;
  explicit Lease(std::shared_ptr<State> state);
  std::shared_ptr<State> state_;
};

class Slot {
 public:
  explicit Slot(Logic initial);
  Slot(const Slot&) = delete;
  Slot& operator=(const Slot&) = delete;
  [[nodiscard]] Result replace(Logic candidate);
  [[nodiscard]] Lease acquire();
  [[nodiscard]] std::uint32_t revision() const;

 private:
  std::shared_ptr<State> state_;
};
} // namespace replacement
