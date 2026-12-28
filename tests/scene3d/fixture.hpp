#pragma once

#include <bit>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gltf_fixture {
using Bytes = std::vector<std::uint8_t>;

inline void append(Bytes& bytes, std::uint32_t value, unsigned width = 4) {
  for (unsigned i = 0; i < width; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}

inline void put(Bytes& bytes, std::size_t offset, std::uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8));
}

inline std::string changed(std::string json, std::string_view from, std::string_view to) {
  return json.replace(json.find(from), from.size(), to);
}

// No host struct casts: glTF numbers and GLB headers are little-endian.
inline Bytes binary(unsigned index_width = 2) {
  Bytes bytes;
  for (const float component : {-1.f, -1.f, 0.f, 0.f, 0.f, 1.f,
                                 1.f, -1.f, 0.f, 0.f, 0.f, 1.f,
                                 0.f,  1.f, 0.f, 0.f, 0.f, 1.f})
    append(bytes, std::bit_cast<std::uint32_t>(component));
  for (const unsigned index : {2u, 0u, 1u}) append(bytes, index, index_width);
  return bytes;
}

inline std::string document(unsigned index_width = 2, bool external = true) {
  const unsigned length = index_width * 3;
  std::string json = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)";
  json += R"("buffers":[{"byteLength":)" + std::to_string(72 + length);
  if (external) json += R"(,"uri":"mesh.bin")";
  json += R"(}],"bufferViews":[{"buffer":0,"byteLength":72,"byteStride":24})";
  if (index_width)
    json += R"(,{"buffer":0,"byteOffset":72,"byteLength":)" + std::to_string(length) + "}";
  json += R"(],"accessors":[
    {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[-1,-1,0],"max":[1,1,0]},
    {"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"})";
  if (index_width) {
    const unsigned type = index_width == 1 ? 5121 : index_width == 2 ? 5123 : 5125;
    json += R"(,{"bufferView":1,"count":3,"type":"SCALAR","componentType":)" + std::to_string(type) + "}";
  }
  json += R"(],"materials":[{"pbrMetallicRoughness":{"baseColorFactor":[0.25,0.5,1,1]}}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"material":0)";
  if (index_width) json += R"(,"indices":2,"mode":4)";
  json += R"(}]}]})";
  return json;
}

inline Bytes glb(std::string json, Bytes bytes) {
  while (json.size() % 4) json += ' ';
  while (bytes.size() % 4) bytes.push_back(0);
  Bytes result;
  append(result, 0x46546c67);
  append(result, 2);
  append(result, static_cast<std::uint32_t>(28 + json.size() + bytes.size()));
  append(result, static_cast<std::uint32_t>(json.size()));
  append(result, 0x4e4f534a);
  result.insert(result.end(), json.begin(), json.end());
  append(result, static_cast<std::uint32_t>(bytes.size()));
  append(result, 0x004e4942);
  result.insert(result.end(), bytes.begin(), bytes.end());
  return result;
}
} // namespace gltf_fixture
