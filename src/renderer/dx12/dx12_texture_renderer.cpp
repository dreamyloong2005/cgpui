#include "dx12_texture_renderer_internal.hpp"
#include "dx12_scene_internal.hpp"
#include "dx12_filter_internal.hpp"
#include "dx12_mesh_internal.hpp"
#include "dx12_compute_internal.hpp"
#include "dx12_native_pass_internal.hpp"
#include "dx12_glyph_native_internal.hpp"
namespace cgpui {
Dx12TextureRenderer::Dx12TextureRenderer() : glyph_native(std::make_unique<Dx12GlyphNative>()) {}
Dx12TextureRenderer::~Dx12TextureRenderer() = default;
} // namespace cgpui
