#include "compact_checks.hpp"

#include <array>

namespace charts_compact_test {

bool shared_edge() {
  charts::Series line;
  CHECK(line.append(std::array{charts::Sample{0, 1}, charts::Sample{1, 1}}));
  charts::Chart chart({7});
  CHECK(chart.add(line, "Seam", {0, 1, 0, 0.45F}));
  chart.set_compact_uploads(true);
  PaintList list;
  constexpr float dpi = 1.75F;
  for (bool overview : {false, true}) {
    chart.set_overview(overview);
    list.clear();
    list.set_scale({dpi});
    const Rect area = overview ? Rect{{0, 0}, {227.7154083251953F, 220}} : Rect{{5, 9}, {458.5F, 300}};
    CHECK(chart.layout(area, {dpi}));
    chart.paint(list, workbench_theme({}));
    std::size_t count = 0;
    float right = chart.plot().origin.x * dpi;
    for (const auto& command : list.commands()) {
      if (command.kind != PaintCommandKind::image) continue;
      const auto& bounds = command.image.bounds;
      // renderer_to_device_pixels scales origin and width independently.
      CHECK(bounds.origin.x * dpi == right);
      right += bounds.size.width * dpi;
      ++count;
    }
    CHECK(count > 1 && right == chart.plot().origin.x * dpi + chart.plot().size.width * dpi);
  }
  // Same raster: fall back for an unrepresentable edge, then move back.
  for (const float left : {0.0F, 0.375F, 0.0F}) {
    list.clear();
    list.set_scale({1.2F});
    CHECK(chart.layout({{left, 0}, {362.5F, 220}}, {1.2F}));
    chart.paint(list, workbench_theme({}));
    CHECK(chart.metrics().builds == 3 && list.image_uploads().size() == 1);
    const auto& bitmap = list.image_uploads().front()->bitmap;
    CHECK((bitmap.width == chart.metrics().width) == (left != 0));
  }
  return true;
}

bool transitions() {
  using namespace cgpui::charts;
  Series sparse, dense;
  CHECK(sparse.append(std::array{Sample{0, 1}, Sample{1024, 1}}));
  std::vector<Sample> wave;
  for (int i = 0; i <= 1024; i += 8) wave.push_back({double(i), double(i % 16)});
  CHECK(dense.append(wave));
  Chart full({9}), candidate({9});
  candidate.set_compact_uploads(true);
  for (auto* chart : {&full, &candidate}) {
    chart->set_overview(true);
    CHECK(chart->add(sparse, "Thin", {1, 0, 0, 0.4F}));
    CHECK(chart->add(sparse, "Dots", {0, 0, 1, 0.6F}, Kind::scatter));
    CHECK(chart->add(dense, "Dense", {0, 1, 0}, Kind::line, false));
    CHECK(chart->add(sparse, "Invisible", {0, 1, 1, 0}, Kind::line, false));
  }
  Rect bounds{{18.125F, 64.25F}, {899.125F, 315.875F}};
  const auto toggle = [&](int i) { return full.toggle(i) && candidate.toggle(i); };
  const auto check = [&](bool packed, bool empty = false) {
    const auto before = candidate.metrics();
    PaintList control, result;
    const auto draw = [&](Chart& chart, PaintList& list) {
      list.set_scale({1.25F});
      CHECK(chart.layout(bounds, {1.25F}));
      chart.paint(list, workbench_theme({}));
      return true;
    };
    CHECK(draw(full, control) && draw(candidate, result));
    const auto m = candidate.metrics();
    CHECK(result.image_invalidations().size() == 1 && result.image_invalidations()[0].value == 9);
    CHECK(m.uploads == before.uploads + !empty && m.builds == before.builds + !empty);
    if (empty) {
      CHECK(!m.vertices && m.bytes == before.bytes && result.image_uploads().empty());
      CHECK(std::ranges::none_of(result.commands(), [](const auto& cmd) {
        return cmd.kind == PaintCommandKind::image;
      }));
      return true;
    }
    CHECK(result.image_uploads().size() == 1 && control.image_uploads().size() == 1);
    const auto& asset = *result.image_uploads()[0];
    CHECK(asset.bitmap.width <= 8192 && asset.bitmap.height <= (packed ? 4096u : 8192u));
    CHECK(asset.id.value == 9 && m.bytes - before.bytes == asset.bitmap.pixels.size());
    std::size_t draws = 0;
    CHECK(restore(result, candidate.plot(), asset, control.image_uploads()[0]->bitmap, packed, draws));
    // Neither a cached rejection nor an already packed image may be
    // uploaded again simply because the same policy was requested.
    result.clear();
    candidate.set_compact_uploads(true);
    CHECK(draw(candidate, result) && result.image_uploads().empty() && result.image_invalidations().empty());
    CHECK(std::ranges::count(result.commands(), PaintCommandKind::image, &PaintCommand::kind) == draws);
    return true;
  };

  CHECK(check(true));
  CHECK(toggle(2) && check(false)); // dense, including after replay
  candidate.request_upload();
  PaintList replay;
  candidate.paint(replay, workbench_theme({}));
  CHECK(replay.image_uploads().size() == 1);
  CHECK(replay.image_uploads()[0]->bitmap.width == candidate.metrics().width);
  replay.clear();
  CHECK(toggle(2) && check(true));
  CHECK(toggle(0) && check(true)); // only dots at the two outer edges
  CHECK(toggle(1) && check(false, true));
  CHECK(toggle(3) && check(false)); // vertices, but entirely transparent
  CHECK(toggle(0) && check(true));
  bounds.size = {32, 16}; // too little room for a padded strip
  CHECK(check(false));
  bounds.size = {5120, 128};
  CHECK(check(true));
  bounds.size = {256, 6000};
  CHECK(toggle(2) && check(false)); // tall dense strip exceeds atlas height
  return true;
}

} // namespace charts_compact_test

int main() { return charts_compact_test::shared_edge() && charts_compact_test::transitions() ? 0 : 1; }
