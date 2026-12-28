#include "wire_internal.hpp"
#include "cgpui/core/utf8.hpp"

namespace cgpui::maps::mvt {
namespace {

std::uint64_t varint(Bytes& input) {
  std::uint64_t value = 0;
  for (unsigned shift = 0; shift <= 63; shift += 7) {
    if (input.empty()) throw DecodeError{"truncated MVT varint"};
    const auto byte = input.front();
    input = input.subspan(1);
    if (shift == 63 && byte > 1) throw DecodeError{"MVT varint overflow"};
    value |= (std::uint64_t{byte} & 127) << shift;
    if (!(byte & 128)) return value;
  }
  throw DecodeError{"MVT varint overflow"};
}

std::uint32_t narrow(std::uint64_t value) {
  if (value > 0xffff'ffffULL) throw DecodeError{"MVT uint32 overflow"};
  return static_cast<std::uint32_t>(value);
}

Bytes take(Bytes& input, std::size_t count) {
  if (count > input.size()) throw DecodeError{"truncated MVT field"};
  const auto bytes = input.first(count);
  input = input.subspan(count);
  return bytes;
}

} // namespace

void check_stop(const std::stop_token& stop) {
  if (stop.stop_requested()) throw DecodeError{"cancelled"};
}

Field next_field(Bytes& input, const std::stop_token& stop) {
  check_stop(stop);
  const auto key = narrow(varint(input));
  Field result{key >> 3, key & 7U};
  if (!result.number) throw DecodeError{"invalid MVT field number"};
  switch (result.type) {
    case 0: result.scalar = varint(input); break;
    case 1: result.payload = take(input, 8); break;
    case 2: {
      const auto size = narrow(varint(input));
      result.payload = take(input, size);
      break;
    }
    case 5: result.payload = take(input, 4); break;
    default: throw DecodeError{"unsupported MVT wire type"};
  }
  return result;
}

std::uint32_t Field::integer() const {
  if (type != 0) throw DecodeError{"expected MVT integer"};
  return narrow(scalar);
}

Bytes Field::message() const {
  if (type != 2) throw DecodeError{"expected MVT bytes"};
  return payload;
}

std::string_view Field::text(std::size_t limit) const {
  const auto bytes = message();
  if (bytes.size() > limit) throw DecodeError{"MVT text limit exceeded"};
  const std::string_view result(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  if (!utf8::valid(result)) throw DecodeError{"invalid MVT UTF-8"};
  return result;
}

void Field::append(std::vector<std::uint32_t>& out, std::size_t limit, const std::stop_token& stop) const {
  // Protobuf permits both unpacked and discontiguous packed fields. A
  // varint may not straddle packed fields. Never reserve a claimed count.
  if (type == 0) {
    if (out.size() >= limit) throw DecodeError{"MVT array limit exceeded"};
    out.push_back(integer());
    return;
  }
  auto input = message();
  while (!input.empty()) {
    if (out.size() >= limit) throw DecodeError{"MVT array limit exceeded"};
    if (out.size() % 256 == 0) check_stop(stop);
    out.push_back(narrow(varint(input)));
  }
}

} // namespace cgpui::maps::mvt
