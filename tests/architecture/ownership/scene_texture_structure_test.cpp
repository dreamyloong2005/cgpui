#include "scene_structure.hpp"

namespace {
using namespace scene_guard;

void textures() {
  leaf("renderer_scene_texture", "cgpui/renderer/scene_texture.hpp",
       {"classSceneTexture", "Result<Handle>create(", "conststd::vector<std::uint8_t>rgba;"});
  const Tokens standalone{"image_decode", "ImageAsset", "cgpui/platform/", "cgpui/scene3d/",
                          "cgpui/ui/", "scene_gltf", "fstream", "filesystem", "windows.h", "vulkan.h"};
  check("include/cgpui/renderer/scene_texture.hpp", {}, standalone);
  check("include/cgpui/renderer/scene_pass.hpp", {"SceneTexture::Handleatlas;", "texture_uploads("}, standalone);
  check("src/renderer/scene/scene_texture.cpp", {"SceneTexture::create("}, standalone, 80);
  check("src/renderer/scene/atlas_internal.hpp", {"structSceneAtlas"}, standalone, 60);
  check("src/renderer/scene/atlas.cpp", {"SceneAtlas::pack(", "blit("}, standalone, 165);
  check("src/renderer/scene/scene_pass.cpp", {"SceneAtlas::pack("}, {"decode_image(", "blit("});
  check("src/scene3d/mesh.cpp", {"mesh.textures", "vertex.texture"}, {"decode_image(", "blit("});
  check("src/scene_gltf/textures.cpp", {"SceneTexture::create(", "decode_image(", "image/png"}, {}, 165);
  check("src/scene_gltf/materials.cpp", {"baseColorTexture", "baseColorFactor"}, {"decode_image("}, 165);
  check("src/scene_gltf/geometry_decode.cpp", {"vertex.uv", "vertex.texture"}, {"decode_image("}, 165);
  check("tests/scene3d/mcpp.toml", {"atlas_test.cpp", "gltf_texture_test.cpp", "target_frame_test.cpp"});
  check("tests/scene3d/targets.cpp", {"texture_probe::run(", "begin_target_frame("}, {"begin_frame("});
  check("tests/scene3d/atlas_probe.hpp", {"with_camera(", "texture_uploads()", "pixel_rgba8(",
        "begin_target_frame("}, {"begin_frame("}, 165);
  check("tests/scene3d/target_frame.cpp", {"ErrorCode::frame_not_ready", "start+3s",
        "request_pixel_capture(", "error.message", "elapsed_ms="}, {"present("}, 60);
  check("tests/scene3d/atlas_sequence.cpp", {"app.run(", "admission.try_begin(renderer,false)",
        "app.request_wakeup_after(2)", "previous.expired(", "64*7"}, {"sleep_for(", "begin_frame("}, 95);
  check("scripts/dev/scene_sails.py", {"TEXCOORD_0", "image/png"}, {}, 165);
  check("tests/ci/scene_fixture_test.py", {"regatta", "test_patterns("}, {}, 165);
}

void sampling() {
  const Tokens native{"ImageUploadBatch", "upload_image(", "decode_image(", "cgpui/ui/",
                      "scene_gltf", "scene_spirv.inc", "scene_dxil.inc", "examples/", "tests/"};
  const std::string dx = "src/renderer/dx12/dx12_scene_";
  const std::string vk = "src/renderer/vulkan/vulkan_scene_";
  const std::string mt = "src/renderer/metal/metal_scene_";
  check(dx + "pipeline.cpp", {"offsetof(SceneVertex,uv)", "D3D12_TEXTURE_ADDRESS_MODE_CLAMP"}, native, 165);
  check(dx + "atlas.cpp", {"CopyTextureRegion(", "source.lock()", "CreateShaderResourceView("}, native, 165);
  check(dx + "record.cpp", {"SetGraphicsRootDescriptorTable("}, native, 165);
  check(dx + "frame.cpp", {"record_texture_upload("}, native, 165);
  check(vk + "pipeline.cpp", {"offsetof(SceneVertex,uv)", "descriptor_set_layout"}, native, 165);
  check(vk + "atlas.cpp", {"vkCmdCopyBufferToImage(", "vulkan_upload_image_barrier(",
                            "committed.lock()", "record_texture_upload("}, native, 165);
  check(vk + "recording.cpp", {"vkCmdBindDescriptorSets(", "target.atlas.record(", "target.atlas.commit("},
        native, 165);
  check(mt + "atlas.mm", {"atlas_source.lock()", "replaceRegion:"}, native, 165);
  check(mt + "record.mm", {"setFragmentTexture:target.atlas", "linear_sampler"}, native, 165);
  check(mt + "frame.mm", {"record_texture_upload("}, native, 165);
  check("src/renderer/vulkan/shaders/scene.slang", {"base_color.Sample(input.uv)"});
  check("src/renderer/metal/shaders/cgpui_scene.slang", {"base_color.Sample(base_sampler,input.uv)"});
  check("tests/renderer/vulkan_scene_recovery_test.cpp", {"texture_uploads()"});
  check("tests/renderer-dx12/dx12_scene_recovery_test.cpp", {"texture_uploads()"});
}
} // namespace

int main() try {
  textures();
  sampling();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
