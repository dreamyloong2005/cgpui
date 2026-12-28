#include "effect_fixture.hpp"
#include "../../src/renderer/planning/effect_geometry_internal.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "cgpui/renderer/planning/command_reports.hpp"

#include <limits>

int main() {
  using namespace cgpui;
  auto data = effect_test::package();
  auto result = EffectProgram::load(data);
  if (!result) return 1;
  for (std::size_t size = 0; size < data.size(); ++size)
    if (EffectProgram::load(std::span{data}.first(size))) return 2;
  for (auto& byte : data) {
    byte ^= std::byte{1};
    if (EffectProgram::load(data)) return 3;
    byte ^= std::byte{1};
  }
  data.push_back(std::byte{0});
  if (EffectProgram::load(data)) return 4;
  data.clear();
  if ((*result)->dxil_fragment()[0] != 0x43425844 ||
      (*result)->spirv_vertex()[0] != 0x07230203) return 5;

  EffectDraw draw{.fallback = {.rect = {{0, 0}, {100, 20}}, .color = {1, 0, 1, 0},
                     .clip_rect = Rect{{2, 2}, {90, 15}},
                     .metadata = {.opacity = .5f, .transform = {0, 1, -1, 0, 20, 0}}},
                  .program = *result, .time = 42};
  draw.params.v[7][3] = 1;
  const auto geometry = build_effect_geometry(draw, {2});
  if (!geometry || geometry->vertices.size() != 4 || geometry->indices.size() != 6 ||
      geometry->draws.size() != 1 || geometry->draws[0].clip_rect->origin.x != 4) return 6;
  const auto& v = geometry->vertices[1];
  if (v.position[0] != 40 || v.position[1] != 200 || v.uv[0] != 1 || v.uv[1] != 0 ||
      v.info != std::array<float, 4>{100, 20, 2, 42} || v.params.v[7][3] != 1 ||
      v.params.v[1][0] != 0 || v.opacity != .5f) return 7;
  draw.params.v[0][1] = std::numeric_limits<float>::infinity();
  if (build_effect_geometry(draw, {1})) return 8;
  draw.params = {};
  if (build_effect_geometry(draw, {0})) return 9;
  draw.fallback.rect.size.width = 0;
  if (!build_effect_geometry(draw, {1})->draws.empty()) return 10;
  RendererDrawCounts counts;
  const RendererCommandStreamItem commands[]{
      {RendererPrimitiveKind::solid_rect, 0}, {RendererPrimitiveKind::effect, 0},
      {RendererPrimitiveKind::effect, 1}, {RendererPrimitiveKind::solid_rect, 1}};
  const auto report = build_renderer_command_report(commands);
  if (report.batches.size() != 4 || report.supported_command_count != 4) return 12;
  if (report.submission_plan_records.size() != 4) return 13;
  renderer_add_draw_count(counts, RendererPrimitiveKind::effect);
  return counts.effect_count == 1 && counts.total_count == 1 &&
      renderer_primitive_kind_name(RendererPrimitiveKind::effect) == "effect" ? 0 : 11;
}
