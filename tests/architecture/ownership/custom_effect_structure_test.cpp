#include "scene_structure.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
using scene_guard::check;
using scene_guard::Tokens;

std::string read(const std::string& path) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  if (!input) throw std::runtime_error(path);
  return {std::istreambuf_iterator<char>(input), {}};
}

void ordered(const std::string& path, Tokens tokens) {
  const auto source = read(path);
  std::size_t pos = 0;
  for (const auto& token : tokens) {
    pos = source.find(token, pos);
    if (pos == std::string::npos) throw std::runtime_error(path + ": missing or out of order: " + token);
    pos += token.size();
  }
}

const std::string metal = "src/renderer/metal/metal_";

void metal_abi() {
  check("scripts/dev/effects/rectangle_metal.slang",
        {"StructuredBuffer<float4>effect_vertices:register(t0)", "ConstantBuffer<float2>effect_viewport:register(b1)",
         "vertex_main(uintvertex_id:SV_VertexID)", "effect_vertices[vertex_id]", "float4v[8]",
         "float4info;float4coverage;EffectParamsparams;", "ConstantBuffer<EffectUniforms>effect_uniforms:register(b0)",
         "fragment_main(", "saturate(color.a)*effect_uniforms.coverage.x"});
  check(metal + "custom_effect_internal.hpp",
        {"weak_ptr<constEffectProgram>program", "__strongid<MTLRenderPipelineState>pipeline",
         "EffectDrawdraw;", "array<simd_float4,6>vertices", "offsetof(MetalEffectUniforms,coverage)==16",
         "offsetof(MetalEffectUniforms,params)==32", "sizeof(MetalEffectUniforms)==160"},
        {"newLibraryWithSource:", "setVertexBytes:", "devtools/", "examples/"}, 75);
  check(metal + "custom_effect_draw.mm",
        {"build_effect_geometry(draw,state.scale)", "metal_resolve_clip(", "quad->indices[i]",
         ".info=first.info", ".coverage={first.opacity,", ".params=first.params", "setScissorRect:effect.scissor",
         "setVertexBytes:effect.vertices.data()length:sizeof(effect.vertices)atIndex:0",
         "setVertexBytes:&viewportlength:sizeof(viewport)atIndex:1",
         "setFragmentBytes:&effect.uniformslength:sizeof(effect.uniforms)atIndex:0",
         "drawPrimitives:MTLPrimitiveTypeTrianglevertexStart:0vertexCount:effect.vertices.size()"},
        {"metal_compile_function(", "renderer_to_device_pixels(", "newBufferWith", "newRenderPipelineState"}, 85);
  ordered(metal + "custom_effect_draw.mm", {"metal_require_effect_target(", "build_effect_geometry(",
          "metal_resolve_clip(", "metal_effect_pipeline("});
}

void metal_pipeline() {
  check(metal + "renderer_internal.hpp", {"metal_custom_effect_internal.hpp", "vector<MetalEffectDraw>effects",
        "vector<MetalEffectPipeline>effect_pipelines"}, {"newLibraryWithSource:", "setFragmentBytes:"});
  check(metal + "pipeline_library.mm", {"initWithBytes:source.data()length:source.size()encoding:NSUTF8StringEncoding",
        "newLibraryWithSource:", "metal_make_color_pipeline(", "MTLBlendFactorSourceAlpha"},
        {"stringWithUTF8String:source", "metal_effect_pipeline("});
  const auto pipeline = metal + "custom_effect_pipeline.mm";
  check(pipeline, {"ErrorCode::invalid_argument", "ErrorCode::unsupported_platform", "metal_vertex().empty()",
        "metal_fragment().empty()", "state.effect_pipelines", "std::erase_if(", "entry.program.expired()",
        "entry.program.lock()==program", "metal_compile_function(state,\"vertex_main\",program->metal_vertex())",
        "metal_compile_function(state,\"fragment_main\",program->metal_fragment())"},
        {"newLibraryWithSource:", "newRenderPipelineState", "drawPrimitives:", "metal_shaders_source.hpp"}, 70);
  ordered(pipeline, {"metal_require_effect_target(program)", "entry.program.lock(", "metal_compile_function(",
          "metal_compile_function(", "metal_make_color_pipeline(", "pipeline.error()", "cache.push_back("});
  check(metal + "device.mm", {"effect_support()constoverride", "prepare_effect(", "metal_effect_pipeline("},
        {"newLibraryWithSource:", "newRenderPipelineState", "build_effect_geometry("});
  check(metal + "frame.mm", {"if(!effect.program)returnRenderFrame::draw_effect(effect)",
        "RendererPrimitiveKind::effect", "commands_.effects.push_back("},
        {"build_effect_geometry(", "metal_compile_function(", "metal_make_color_pipeline(", "setFragmentBytes:"});
  ordered(metal + "frame.mm", {"metal_prepare_effects(", "metal_encode_scene_passes(", "metal_upload_images(",
          "metal_encode_frame_draw("});
  check(metal + "frame_draws.mm", {"caseRendererPrimitiveKind::effect:", "metal_encode_effect("});
  check(metal + "command_batches.mm", {"item.primitive_kind==RendererPrimitiveKind::effect)returnfalse;"});
  check(metal + "diagnostics.mm", {"draw.pipeline==nil", "submitted_draws.effect_count-=culled",
        "compare_renderer_frame_work(planned,submitted)"});
  check("tests/renderer/mcpp.toml", {"metal/metal_*.mm"});
  check("scripts/ci/macos-example-smoke.sh", {"test-ptests/renderermetal_effect_pixel_test"});
  const std::string test = "tests/renderer/metal/metal_effect_pixel_test.mm";
  check(test, {"EffectProgram::load(bytes)", "block.slots[7]", "block.coverage.x", "block.info!=float4(16,8,2,42)",
        "planned_draws.effect_count==3", "submitted_draws.effect_count==2", "metal_pixel_near(",
        "#errorrejected_candidate", "ErrorCode::renderer_initialization_failed"},
        {"effect_fixture.hpp", "newLibraryWithSource:", "metal_custom_effect_internal.hpp"}, 120);
  ordered(test, {"prepare_effect(*good)", "prepare_effect(*broken)", "prepare_effect(*good)", "paint(**renderer"});
}
} // namespace

int main() {
  try {
    metal_abi();
    metal_pipeline();
    for (const auto* name : {"renderer/effect_program", "renderer/effect_draw", "ui/effect_paint"}) {
      auto text = read("include/cgpui/" + std::string(name) + ".hpp");
      for (const auto* native : {"src/", "windows.h", "VkDevice", "D3D12", "Metal/Metal", "MTLRenderPipelineState",
                                 "slangc", "devtools/"})
        if (text.contains(native)) return 1;
    }
    if (!read("src/ui/paint_effect.cpp").contains("PaintList::draw_effect(") ||
        !read("src/ui/render_view_commands.cpp").contains("frame.draw_effect(") ||
        !read("src/renderer/planning/effect_geometry.cpp").contains("build_solid_rect_geometry(") ||
        !read("src/renderer/renderer_selection_metadata.cpp").contains("renderer_->effect_support()"))
      return 2;
    for (const auto* file : {"effect_program.cpp", "dx12/dx12_effect.cpp", "vulkan/vulkan_custom_effects.cpp",
                              "metal/metal_custom_effect_draw.mm", "metal/metal_custom_effect_pipeline.mm"}) {
      auto code = read("src/renderer/" + std::string(file));
      for (const auto* forbidden : {"examples/", "slangc", "DxcCreateInstance", "devtools/"})
        if (code.contains(forbidden)) return 3;
    }
    if (!read("src/renderer/dx12/dx12_native_retirement.cpp").contains("effect_pipelines.clear()") ||
        !read("src/renderer/vulkan/vulkan_swapchain_lifecycle.cpp").contains("release_pipelines(") ||
        !read("src/renderer/vulkan/vulkan_presentation.cpp").contains("vulkan_build_frame_batches(draw_order") ||
        !read("src/renderer/vulkan/vulkan_frame_batches.cpp").contains("renderer_plan_append_command_batch(") ||
        !read("src/renderer/vulkan/vulkan_command_recording.cpp").contains("effects.custom") ||
        !read("src/renderer/vulkan/vulkan_frame_draw_recording.cpp").contains("custom->record("))
      return 4;
    if (!read("tests/renderer-neutral/mcpp.toml").contains("effect_program_test.cpp") ||
        !read("tests/ui/mcpp.toml").contains("effect_submission_test.cpp") ||
        !read("tests/devtools/mcpp.toml").contains("lab_effect_probe")) return 5;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 6;
  }
}
