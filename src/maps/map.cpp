#include "map_internal.hpp"
#include "cgpui/raster/batch.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace cgpui::maps {
namespace {

resources::ImageLimits constrain(resources::ImageLimits limits, TilePolicy policy) {
  const std::uint64_t lifetime = 1000ULL * policy.lifetime_seconds;
  if (lifetime && (!limits.cache_lifetime_ms || lifetime < limits.cache_lifetime_ms))
    limits.cache_lifetime_ms = lifetime;
  return limits;
}

} // namespace

Map::State::State(ImageAssetId first, std::shared_ptr<const TileSource> provider,
                  resources::ImageLimits limits)
    : source(std::move(provider)), credit(source ? source->attribution() : ""),
      policy(source ? source->policy() : TilePolicy{}),
      pool({first.value + 1}, constrain(limits, policy)), capacity(limits.jobs.queued) {
  if (!first.value || credit.find_first_not_of(" \t\r\n") == std::string::npos)
    throw std::invalid_argument("Map requires image IDs, a tile source and attribution");
  image.id = first;
}

Map::Map(ImageAssetId first, std::shared_ptr<const TileSource> source, resources::ImageLimits limits)
    : state_(std::make_shared<State>(first, std::move(source), limits)) {}
Map::~Map() = default;
MapCamera& Map::camera() { return state_->camera; }
const MapCamera& Map::camera() const { return state_->camera; }
std::optional<std::uint64_t> Map::selected() const { return state_->selection; }
const std::string& Map::attribution() const { return state_->credit; }
resources::ImageStats Map::stats() const { return state_->pool.stats(); }
void Map::retry() { state_->pool.retry(); }

bool Map::add(Feature feature) {
  if (!state_->layer.add(std::move(feature))) return false;
  state_->dirty = true;
  return true;
}

void Map::clear_features() {
  ++state_->feature_epoch;
  state_->selection.reset();
  state_->layer.clear();
  state_->dirty = true;
}

void Map::request_upload() {
  state_->pool.request_upload();
  state_->pending = true;
}

void Map::reserve_uploads(resources::UploadBudget& remaining) {
  state_->pool.reserve_uploads(remaining);
}

resources::Key Map::State::key(TileId id) {
  return (resources::Key{id.z + 1} << 40) | (resources::Key{id.x} << 20) | id.y;
}

std::string Map::visible_error() const {
  const auto& s = *state_;
  if (s.ready) for (const auto& tile : s.tiles) {
    if (!tile.visible) continue;
    auto error = s.pool.error(State::key(tile.id));
    if (!error.empty()) return error;
  }
  return {};
}

bool Map::visible_ready() const {
  const auto current = stats();
  return state_->ready && current.visible && current.visible == current.ready;
}

bool Map::State::plan_tiles() {
  tiles = camera.tiles(policy.prefetch ? 1 : 0);
  plan.clear();
  using resources::Priority;
  for (bool visible : {true, false}) {
    for (const auto& tile : tiles) {
      if (tile.visible != visible) continue;
      const auto id = key(tile.id);
      if (std::ranges::find(plan, id, &resources::Demand::key) != plan.end()) continue;
      if (plan.size() == capacity) {
        if (visible) return false;
        break;
      }
      plan.push_back({id, visible ? Priority::visible : Priority::adjacent, 1 << 20, 256 * 256 * 4});
    }
  }
  return true;
}

void Map::State::schedule(const WindowRuntimeContext& cx) {
  pool.update(cx, plan, [provider = source](resources::Key id, std::stop_token stop) {
    const auto z = static_cast<unsigned>((id >> 40) - 1);
    auto tile = provider->load({z, static_cast<unsigned>((id >> 20) & 0xfffff),
                                  static_cast<unsigned>(id & 0xfffff)}, stop);
    if (tile && (tile->width != 256 || tile->height != 256))
      tile = std::unexpected("Expected a 256 x 256 XYZ tile");
    return tile;
  });
}

bool Map::State::refresh(Rect bounds, float dpi) {
  const auto [w, h] = bounds.size;
  const auto width = std::ceil(static_cast<double>(w) * dpi);
  const auto height = std::ceil(static_cast<double>(h) * dpi);
  if (!camera.bounds().size.width || w < 220 || h < 120 ||
      !(width > 0 && width <= 8192 && height > 0 && height <= 8192) ||
      width * height > 8 * 1024 * 1024) return false;
  const auto old = rendered.bounds();
  if (ready && !dirty && camera.center() == rendered.center() && camera.zoom() == rendered.zoom() &&
      old.origin.x == bounds.origin.x && old.origin.y == bounds.origin.y &&
      old.size.width == w && old.size.height == h && scale == dpi) return true;
  if (!plan_tiles()) return false;
  layer.layout(camera);
  if (!layer.visible().empty()) {
    raster::Batch batch;
    if (!batch.reset(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height))) return false;
    layer.draw(batch, dpi);
    image.bitmap = std::move(batch.bitmap);
  } else image.bitmap = {};
  image.logical_size = bounds.size;
  pending = true;
  dirty = false;
  rendered = camera;
  scale = dpi;
  return true;
}

bool Map::layout(Rect bounds, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  // A delayed hide from the previous dock host must not cancel current tiles.
  if (!bounds.size.width && !bounds.size.height && s.owner != cx.current_window().runtime_id()) return false;
  s.bind_owner(cx);
  s.layout_frame = cx.frame_index;
  s.camera.layout(bounds);
  if (!s.refresh(bounds, cx.scale.value)) {
    s.preedit = false;
    if (s.drag) {
      s.camera = s.drag->saved;
      s.drag.reset();
      cx.release_pointer(s.element);
    }
    s.camera.layout({});
    s.pool.update(cx, {}, {});
    s.ready = false;
    return false;
  }
  s.schedule(cx);
  if (!s.home) s.home = s.camera;
  s.ready = true;
  return true;
}

} // namespace cgpui::maps
