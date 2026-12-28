// Installed public headers only. These checks exercise CPU construction,
// validation and ownership, never a window, device, compiler or GPU queue.
#if defined(SAMPLE_SCENE_PASS)
#include "cgpui/renderer/scene_pass.hpp"
#elif defined(SAMPLE_SCENE3D)
#include "cgpui/scene3d/model.hpp"
#elif defined(SAMPLE_SCENE_GLTF)
#include "cgpui/scene3d/gltf.hpp"
#endif
#ifdef SAMPLE_IMAGE_FILTER
#include "cgpui/renderer/image_filter.hpp"
#endif
#ifdef SAMPLE_MESH_PASS
#include "cgpui/renderer/mesh_pass.hpp"
#endif
#ifdef SAMPLE_COMPUTE
#include "cgpui/renderer/compute_pass.hpp"
#endif
#ifdef SAMPLE_RENDER_GRAPH
#include "cgpui/renderer/render_graph.hpp"
#endif
#ifdef SAMPLE_NATIVE_PASS
#include "cgpui/renderer/native_pass.hpp"
#endif
#ifdef SAMPLE_NATIVE_VULKAN
#include "cgpui/renderer/native_vulkan.hpp"
#endif
#ifdef SAMPLE_EXTERNAL_VULKAN
#include "cgpui/renderer/external_vulkan.hpp"
#include "cgpui/renderer/vulkan_producer.hpp"
#endif
#ifdef SAMPLE_NATIVE_DX12
#include "cgpui/renderer/native_dx12.hpp"
#endif
#ifdef SAMPLE_EXTERNAL_DX12
#include "cgpui/renderer/dx12_producer.hpp"
#endif
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main() {
  using namespace cgpui;
#if defined(SAMPLE_SCENE_PASS) || defined(SAMPLE_SCENE3D)
  std::vector<SceneVertex> triangle{
      {{-1,-1,0}, {0,0,1}, {1,0,0}}, {{1,-1,0}, {0,0,1}, {0,1,0}}, {{0,1,0}, {0,0,1}, {0,0,1}}};
#endif
#ifdef SAMPLE_SCENE_PASS
  const ScenePass::Matrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  auto scene = ScenePass::create(std::move(triangle), {0,1,2}, identity, {0,0,0,1});
  if (!scene || (*scene)->indices.size() != 3 || !(*scene)->atlas || (*scene)->renders()) return 1;
#elif defined(SAMPLE_SCENE3D)
  auto model = scene3d::PreparedModel::create({{.id = 1, .vertices = std::move(triangle), .indices = {0,1,2}}});
  if (!model || (*model)->mesh_count() != 1 || (*model)->triangle_count() != 1) return 2;
#elif defined(SAMPLE_SCENE_GLTF)
  constexpr auto json = R"({
    "asset":{"version":"2.0"}, "scene":0, "scenes":[{"nodes":[0]}], "nodes":[{"mesh":0}],
    "buffers":[{"uri":"triangle.bin","byteLength":72}],
    "bufferViews":[{"buffer":0,"byteLength":72,"byteStride":24}],
    "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[-1,-1,0],"max":[1,1,0]},
                 {"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1}}]}]
  })";
  constexpr float data[]{-1,-1,0, 0,0,1, 1,-1,0, 0,0,1, 0,1,0, 0,0,1};
  std::array<std::uint8_t, sizeof(data)> bytes{};
  for (std::size_t i = 0; i < bytes.size(); ++i)
    bytes[i] = static_cast<std::uint8_t>(std::bit_cast<std::uint32_t>(data[i / 4]) >> (8 * (i % 4)));
  auto meshes = scene3d::load_gltf(json, "triangle.bin", bytes);
  if (!meshes || meshes->size() != 1) return 3;
  auto model = scene3d::PreparedModel::create(std::move(*meshes));
  if (!model || (*model)->triangle_count() != 1) return 4;
#endif

#ifdef SAMPLE_IMAGE_FILTER
  std::array<std::uint8_t, 4> color{17,32,64,255};
  auto filter = ImageFilter::create(1, 1, color);
  color[0] = 0;
  if (!filter || (*filter)->rgba.size() != 4 || (*filter)->rgba.front() != 17 || (*filter)->renders()) return 5;
#endif
#if defined(SAMPLE_COMPUTE) || defined(SAMPLE_MESH_PASS) || defined(SAMPLE_RENDER_GRAPH)
  // No application shader package is bundled. Verify both the real loader
  // and the recorder reject missing data rather than inventing a program.
  const auto invalid = [](const auto& value) { return !value && value.error().code == ErrorCode::invalid_argument; };
#endif
#ifdef SAMPLE_MESH_PASS
  if (!MeshPass::support(RendererBackend::vulkan) || !invalid(MeshProgram::load({})) ||
      !invalid(MeshPass::create({}))) return 6;
#endif
#ifdef SAMPLE_COMPUTE
  if (!ComputePass::support(RendererBackend::vulkan) || !invalid(ComputeProgram::load({})) ||
      !invalid(ComputePass::create({}))) return 7;
#endif
#ifdef SAMPLE_RENDER_GRAPH
  RenderGraph graph;
  auto output = graph.image();
  if (!output || output->expired() || !invalid(RenderGraph::load_mesh({}))) return 8;
  auto writer = graph.declare_pass({*output});
  if (!writer || !invalid(graph.declare_pass({*output}))) return 9;
#if defined(SAMPLE_COMPUTE) && defined(SAMPLE_IMAGE_FILTER)
  if (!invalid(writer->dispatch(*output, {})) || !writer->filter(*output, *filter)) return 10;
#endif
  if (!invalid(graph.compile(*output))) return 11; // A UI export needs a mesh.
  graph.reset();
  if (!output->expired()) return 12;
#endif

#ifdef SAMPLE_NATIVE_PASS
  if (!NativePass::support(RendererBackend::vulkan) || NativePass::support(RendererBackend::unknown)) return 13;
#endif
#ifdef SAMPLE_NATIVE_VULKAN
  auto native = make_vulkan_native_pass({4,3}, {}, [](const VulkanNativeContext&, void*) noexcept {});
  if (!native || (*native)->expired() || (*native)->backend != RendererBackend::vulkan) return 14;
#endif
#ifdef SAMPLE_EXTERNAL_VULKAN
  if (VulkanImageRequest{}.producer_family != UINT32_MAX || VulkanExternalImage{}.timeline ||
      VulkanExternalImage{}.value) return 19;
#ifdef SAMPLE_NATIVE_VULKAN
  // Only the combined sample pulls the backend. The factory-only test
  // must not pay for renderer creation or need a real window.
  if (auto empty = create_vulkan_renderer_with_producer({});
      empty || empty.error().code != ErrorCode::renderer_initialization_failed) return 21;
#endif
  auto stream = make_vulkan_external_image({4,3}, {}, [](const VulkanImageRequest&, void*) noexcept {
    return VulkanExternalImage{.status = ExternalImageStatus::pending};
  });
  if (!stream || (*stream)->expired() || (*stream)->backend != RendererBackend::vulkan) return 15;
#endif
#ifdef SAMPLE_NATIVE_DX12
  auto native = make_dx12_native_pass({4,3}, {}, [](const Dx12NativeContext&, void*) noexcept {});
  if (!native || (*native)->expired() || (*native)->backend != RendererBackend::dx12) return 16;
#endif
#ifdef SAMPLE_EXTERNAL_DX12
  if (Dx12ExternalImage{}.fence || Dx12ExternalImage{}.value || Dx12ImageRequest{}.producer) return 20;
#ifdef SAMPLE_NATIVE_DX12
  if (dx12_producer_queue({})) return 22;
#endif
  auto stream = make_dx12_external_image({4,3}, {}, [](const Dx12ImageRequest&, void*) noexcept {
    return Dx12ExternalImage{.status = ExternalImageStatus::pending};
  });
  if (!stream || (*stream)->expired() || (*stream)->backend != RendererBackend::dx12) return 17;
#endif
#if (defined(SAMPLE_NATIVE_VULKAN) && defined(SAMPLE_EXTERNAL_VULKAN)) || \
    (defined(SAMPLE_NATIVE_DX12) && defined(SAMPLE_EXTERNAL_DX12))
  if (*native == *stream || (*native)->width != (*stream)->width || (*native)->height != (*stream)->height) return 18;
#endif
  return 0;
}
