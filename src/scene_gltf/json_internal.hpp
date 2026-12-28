#pragma once

#include "cgpui/core/error.hpp"
#include "cancellation_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace cgpui::scene3d::gltf {

struct Json {
  // Decimal metadata belongs to the number, not every JSON node. Offsets
  // and unit components have different rules when a double rounds to ±1.
  struct Number {
    double value;
    bool unsigned_integer;
    bool unit_magnitude;
  };
  using Array = std::vector<Json>;
  using Object = std::map<std::string, Json, std::less<>>;
  std::variant<std::nullptr_t, bool, Number, std::string, Array, Object> value;

  [[nodiscard]] const Json* find(std::string_view key) const;
  [[nodiscard]] const Json& at(std::string_view key) const;
  [[nodiscard]] const Array& array() const;
  [[nodiscard]] std::string_view text() const;
  [[nodiscard]] double number() const;
  [[nodiscard]] float unit_value() const;
  [[nodiscard]] double signed_unit_value() const;
  [[nodiscard]] std::uint32_t index() const;
  [[nodiscard]] bool boolean() const;
  void keys(std::initializer_list<std::string_view> allowed) const;
};

[[nodiscard]] Json parse_json(std::string_view input, const std::stop_token& stop = {});
[[noreturn]] void invalid(std::string_view message);
[[noreturn]] void too_large(std::string_view message);

} // namespace cgpui::scene3d::gltf
