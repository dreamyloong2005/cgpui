#pragma once

#include <string>

namespace cgpui {
namespace grid_detail { struct Formula; }

// A length-percentage which cannot be reduced to a single px + % pair.
// A null handle keeps the ordinary GridTrack factories constant expressions.
// Copies share immutable code, including across expanded repeat() lists.
class GridCalculation {
public:
  constexpr GridCalculation() noexcept = default;
  constexpr GridCalculation(const GridCalculation& other) noexcept : data_(other.data_) {
    if (data_) retain();
  }
  constexpr GridCalculation& operator=(const GridCalculation& other) noexcept {
    if (data_ != other.data_) {
      if (data_) release();
      data_ = other.data_;
      if (data_) retain();
    }
    return *this;
  }
  constexpr ~GridCalculation() { if (data_) release(); }

  [[nodiscard]] constexpr explicit operator bool() const noexcept { return data_ != nullptr; }
  // Resolve before the property's range clamp (margins may be negative).
  [[nodiscard]] float resolve(float basis) const;
  [[nodiscard]] std::string css() const;

private:
  friend struct grid_detail::Formula;
  struct Data;
  const Data* data_ = nullptr;
  void retain() const noexcept;
  void release() const noexcept;
};

} // namespace cgpui
