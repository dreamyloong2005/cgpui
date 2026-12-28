#include "json_internal.hpp"

#include <algorithm>

namespace cgpui::scene3d::gltf {
namespace {

template<class T>
const T& require(const Json& node, std::string_view error) {
  if (auto* result = std::get_if<T>(&node.value)) return *result;
  invalid(error);
}

const Json::Object& object(const Json& node) {
  return require<Json::Object>(node, "expected a JSON object");
}

} // namespace

void invalid(std::string_view message) {
  throw Error{ErrorCode::invalid_argument, std::string(message)};
}

void too_large(std::string_view message) {
  throw Error{ErrorCode::asset_too_large, std::string(message)};
}

const Json* Json::find(std::string_view key) const {
  const auto& fields = object(*this);
  const auto it = fields.find(key);
  return it == fields.end() ? nullptr : &it->second;
}

const Json& Json::at(std::string_view key) const {
  if (const auto* result = find(key)) return *result;
  invalid("missing required JSON field: " + std::string(key));
}

const Json::Array& Json::array() const {
  return require<Array>(*this, "expected a JSON array");
}

std::string_view Json::text() const {
  return require<std::string>(*this, "expected a JSON string");
}

double Json::number() const {
  return require<Number>(*this, "expected a JSON number").value;
}

float Json::unit_value() const {
  const auto& n = require<Number>(*this, "expected a JSON number");
  if (!n.unit_magnitude || n.value < 0) invalid("expected a number in [0,1]");
  return static_cast<float>(n.value);
}

double Json::signed_unit_value() const {
  const auto& n = require<Number>(*this, "expected a JSON number");
  if (!n.unit_magnitude) invalid("expected a number in [-1,1]");
  return n.value;
}

std::uint32_t Json::index() const {
  const auto& n = require<Number>(*this, "expected a JSON number");
  if (!n.unsigned_integer) invalid("expected an unsigned 32-bit integer");
  return static_cast<std::uint32_t>(n.value);
}

bool Json::boolean() const {
  return require<bool>(*this, "expected a JSON boolean");
}

void Json::keys(std::initializer_list<std::string_view> allowed) const {
  for (const auto& field : object(*this)) {
    if (std::ranges::find(allowed, field.first) == allowed.end())
      invalid("unsupported JSON field");
  }
}

} // namespace cgpui::scene3d::gltf
