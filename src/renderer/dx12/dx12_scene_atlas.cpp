#include "dx12_scene_internal.hpp"
#include "../scene_image_observer_internal.hpp"
#include "dx12_command_observation_internal.hpp"
#include "dx12_resource_transition_internal.hpp"
#include "dx12_state_internal.hpp"
#include "dx12_texture_upload_frame_internal.hpp"

#include <algorithm>

namespace cgpui {
namespace {
constexpr auto rgba = DXGI_FORMAT_R8G8B8A8_UNORM;

Result<void> allocate(Dx12State& state, const SceneTexture& source, Dx12SceneAtlas& atlas) {
  auto& device = *state.device.Get();
  D3D12_RESOURCE_DESC desc{};
  desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  desc.Width = source.width;
  desc.Height = source.height;
  desc.DepthOrArraySize = desc.MipLevels = 1;
  desc.SampleDesc.Count = 1;
  desc.Format = rgba;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  const auto hr = device.CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc,
      D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&atlas.resource));
  if (FAILED(hr)) return std::unexpected(dx12_error(hr, "scene atlas allocation"));
  if (auto* observer = detail::SceneImageObserver::current)
    observer->native_texture(detail::SceneImage::atlas, atlas.resource.Get());
  auto srv = state.srv_pool->allocate(device, 1);
  if (!srv) return std::unexpected(srv.error());
  D3D12_SHADER_RESOURCE_VIEW_DESC view{};
  view.Format = rgba;
  view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
  view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  view.Texture2D.MipLevels = 1;
  device.CreateShaderResourceView(atlas.resource.Get(), &view, srv->cpu());
  dx12_observe_command(state, {.kind = Dx12CommandEventKind::descriptor_write,
      .object = atlas.resource.Get(), .object2 = srv->heap(), .a = srv->cpu().ptr, .b = srv->gpu().ptr});
  atlas.srv = std::move(*srv);
  atlas.width = source.width;
  atlas.height = source.height;
  return {};
}

Result<void> stage_atlas(Dx12State& state, const SceneTexture& source, Dx12SceneAtlas& atlas) {
  if (auto valid = dx12_validate_texture_upload_state(state); !valid) return valid;
  const Dx12TextureSourceView pixels{source.width, source.height, source.width * 4, rgba, source.rgba};
  auto upload = state.texture_uploads->upload_view(*state.device.Get(), pixels);
  if (!upload) return std::unexpected(upload.error());
  if (atlas.resource) {
    dx12_transition(*state.commands.Get(), *atlas.resource.Get(),
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
  } else if (auto ok = allocate(state, source, atlas); !ok) return ok;

  D3D12_TEXTURE_COPY_LOCATION from{};
  from.pResource = upload->resource;
  from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  from.PlacedFootprint = upload->footprint;
  D3D12_TEXTURE_COPY_LOCATION to{};
  to.pResource = atlas.resource.Get();
  to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  state.commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
  dx12_transition(*state.commands.Get(), *atlas.resource.Get(),
                  D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
  return {};
}
} // namespace

void dx12_reserve_scene_atlases(Dx12SceneCache& cache, std::span<const ScenePass* const> scenes) {
  // The previous DIRECT list is retired. A failed list may not have
  // reached the copy or its barrier: discard every unpublished slot.
  for (auto& slot : cache.atlases) {
    if (!slot.published) {
      if (slot.resource) slot = Dx12SceneAtlas{};
      continue;
    }
    const auto source = slot.source.lock();
    if (!source || std::ranges::none_of(scenes, [&](auto* scene) { return scene->atlas == source; }))
      slot.source.reset();
  }
  // Protect exact hits (including later views) before reserving spare
  // allocations. A reservation is not a copy; only its first draw stages it.
  for (const auto* scene : scenes) {
    const auto& source = scene->atlas;
    if (std::ranges::any_of(cache.atlases, [&](const auto& slot) { return slot.source.lock() == source; }))
      continue;
    for (auto& slot : cache.atlases) {
      if (!slot.source.expired() || slot.width != source->width || slot.height != source->height) continue;
      slot.source = source;
      slot.published = false;
      break;
    }
  }
  for (auto& slot : cache.atlases)
    if (slot.resource && slot.source.expired()) slot = Dx12SceneAtlas{};
}

Result<const Dx12SrvAllocation*> dx12_prepare_scene_atlas(
    Dx12State& state, Dx12SceneCache& cache, const std::shared_ptr<const ScenePass>& scene) {
  // An earlier copy on the same DIRECT list already transitioned the image.
  // This also shares the white default and deduplicates multi-view cameras.
  for (auto& atlas : cache.atlases) {
    if (atlas.source.lock() != scene->atlas) continue;
    if (!atlas.published && atlas.uploaded_by.expired()) {
      if (auto ok = stage_atlas(state, *scene->atlas, atlas); !ok) return std::unexpected(ok.error());
      atlas.uploaded_by = scene;
    }
    return &atlas.srv;
  }
  for (auto& slot : cache.atlases) {
    if (slot.resource) continue;
    Dx12SceneAtlas next;
    if (auto ok = stage_atlas(state, *scene->atlas, next); !ok) return std::unexpected(ok.error());
    next.source = scene->atlas;
    next.uploaded_by = scene;
    slot = std::move(next);
    return &slot.srv;
  }
  return std::unexpected(dx12_error(E_UNEXPECTED, "scene atlas target budget"));
}
} // namespace cgpui
