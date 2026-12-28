#pragma once

#include "fixture.hpp"

namespace gltf_fixture {

// Opaque red/green above blue/white. Tiny PNGs include real zlib streams
// and checksums, even for the dimension/total-pixel limit cases.
inline Bytes corners() {
  return {
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82,
      0, 0, 0, 2, 0, 0, 0, 2, 8, 6, 0, 0, 0, 114, 182, 13,
      36, 0, 0, 0, 18, 73, 68, 65, 84, 120, 218, 99, 248, 207, 192, 240,
      31, 12, 129, 52, 24, 0, 0, 73, 200, 9, 247, 3, 217, 100, 241, 0,
      0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130};
}

inline Bytes transparent() {
  return {
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82,
      0, 0, 0, 1, 0, 0, 0, 1, 8, 6, 0, 0, 0, 31, 21, 196,
      137, 0, 0, 0, 13, 73, 68, 65, 84, 120, 218, 99, 248, 255, 255, 255,
      63, 0, 9, 250, 3, 252, 140, 69, 161, 87, 0, 0, 0, 0, 73, 69,
      78, 68, 174, 66, 96, 130};
}

inline Bytes too_wide() {
  return {
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82,
      0, 0, 8, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 141, 173, 24,
      97, 0, 0, 0, 12, 73, 68, 65, 84, 120, 218, 99, 96, 24, 233, 0,
      0, 1, 2, 0, 1, 22, 224, 213, 42, 0, 0, 0, 0, 73, 69, 78,
      68, 174, 66, 96, 130};
}

inline Bytes full_image() {
  Bytes bytes{
      137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82,
      0, 0, 8, 0, 0, 0, 8, 0, 1, 0, 0, 0, 0, 154, 220, 238,
      157, 0, 0, 2, 21, 73, 68, 65, 84, 120, 218, 237, 193, 49, 1, 0,
      0, 0, 194, 160, 245, 79, 237, 109, 7, 160};
  bytes.insert(bytes.end(), 510, 0);
  bytes.insert(bytes.end(), {
      222, 0, 8, 120, 0, 1, 250, 45, 166, 187, 0, 0, 0, 0, 73, 69,
      78, 68, 174, 66, 96, 130});
  return bytes;
}

struct Fixture {
  std::string json;
  Bytes bytes;
};

// Separate UV view for a triangle. Each source contributes one primitive;
// they all share POSITION, NORMAL, UV and the linear sampler.
inline Fixture textured(const std::vector<Bytes>& sources) {
  Fixture fixture;
  auto& [json, bytes] = fixture;
  bytes = binary(0);
  for (float uv : {0.f, 1.f, 1.f, 1.f, .5f, 0.f}) append(bytes, std::bit_cast<std::uint32_t>(uv));
  std::string views, images, textures, materials, primitives;
  for (std::size_t i = 0; i < sources.size(); ++i) {
    const auto index = std::to_string(i);
    const auto& source = sources[i];
    if (i) {
      images += ',';
      textures += ',';
      materials += ',';
      primitives += ',';
    }
    while (bytes.size() % 4) bytes.push_back(0);
    views += R"(,{"buffer":0,"byteOffset":)" + std::to_string(bytes.size()) +
             R"(,"byteLength":)" + std::to_string(source.size()) + "}";
    bytes.insert(bytes.end(), source.begin(), source.end());
    images += R"({"mimeType":"image/png","bufferView":)" + std::to_string(i + 2) + "}";
    textures += R"({"sampler":0,"source":)" + index + "}";
    materials += R"({"pbrMetallicRoughness":{"baseColorFactor":[1,0.5,0.25,1],"baseColorTexture":{"index":)"
                 + index + "}}}";
    primitives += R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2},"material":)" + index + "}";
  }
  json = R"({"asset":{"version":"2.0"},"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],)";
  json += R"("buffers":[{"uri":"mesh.bin","byteLength":)" + std::to_string(bytes.size()) + "}],";
  json += R"("bufferViews":[{"buffer":0,"byteLength":72,"byteStride":24},
          {"buffer":0,"byteOffset":72,"byteLength":24})" + views + "],";
  json += R"("accessors":[
      {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[-1,-1,0],"max":[1,1,0]},
      {"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"},
      {"bufferView":1,"count":3,"componentType":5126,"type":"VEC2","min":[0,0],"max":[1,1]}],
      "samplers":[{"magFilter":9729,"minFilter":9729,"wrapS":33071,"wrapT":33071}],)";
  json += R"("images":[)" + images + R"(],"textures":[)" + textures + R"(],"materials":[)" + materials + "],";
  json += R"("meshes":[{"primitives":[)" + primitives + "]}]}";
  return fixture;
}
} // namespace gltf_fixture
