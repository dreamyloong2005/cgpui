#include "../../examples/charts/scene.hpp"
#include "compact_checks.hpp"

namespace charts_compact_test {

bool run(float dpi) {
  lab::charts::Scene reference, candidate;
  auto& chart = candidate.chart;
  chart.set_compact_uploads(true);
  const auto theme = workbench_theme({});
  Rect bounds{{20, 84}, {1120, 502}};
  PaintList full, list;
  full.set_scale({dpi});
  list.set_scale({dpi});
  ImageAsset resident;
  std::size_t bytes = 0, baseline = 0, commands = 0, draws = 0;
  for (int step = 0; step <= 35; ++step) {
    full.clear();
    list.clear();
    if (step) CHECK(reference.append_signal(4096) && candidate.append_signal(4096));
    const auto prior = chart.metrics();
    CHECK(reference.chart.layout(bounds, {dpi}) && chart.layout(bounds, {dpi}));
    reference.chart.paint(full, theme);
    chart.paint(list, theme);
    const auto m = chart.metrics();
    CHECK(m.visible == 1'000'000 + 4096u * step && m.width == 1024 * dpi && m.height == 422 * dpi);
    CHECK(m.builds == prior.builds + 1 && m.queries == prior.queries + 1 && m.uploads == prior.uploads + 1);
    CHECK(full.image_uploads().size() == 1 && list.image_uploads().size() == 1);
    const auto& image = *list.image_uploads().front();
    const auto& raw = *full.image_uploads().front();
    CHECK(image.id == raw.id && image.id.value && m.bytes - prior.bytes == image.bitmap.pixels.size());
    CHECK(list.image_invalidations().size() == 1 && list.image_invalidations().front() == image.id);
    CHECK(raw.bitmap.width == m.width && raw.bitmap.height == m.height);
    CHECK(restore(list, chart.plot(), image, raw.bitmap, true, draws));
    if (step > 5) {
      baseline += raw.bitmap.pixels.size();
      bytes += image.bitmap.pixels.size();
      commands += draws;
    }
    if (step == 35) resident = image;
  }
  const auto& raw = full.image_uploads().front()->bitmap;
  const auto cached = chart.metrics();
  const auto paint = [&](bool upload, bool packed) {
    list.clear();
    const auto before = chart.metrics();
    CHECK(chart.layout(bounds, {dpi}));
    chart.paint(list, theme);
    const auto m = chart.metrics();
    CHECK(m.uploads == before.uploads + upload && m.queries == cached.queries && m.builds == cached.builds);
    CHECK(list.image_uploads().size() == upload && list.image_invalidations().size() == upload);
    const auto& expected = packed ? resident : *full.image_uploads().front();
    CHECK(m.bytes == before.bytes + (upload ? expected.bitmap.pixels.size() : 0));
    if (upload) {
      const auto& sent = *list.image_uploads().front();
      CHECK(sent.id == expected.id && list.image_invalidations().front() == sent.id && tight(sent.bitmap));
      CHECK(sent.bitmap.width == expected.bitmap.width && sent.bitmap.pixels == expected.bitmap.pixels);
    }
    return restore(list, chart.plot(), expected, raw, packed, draws);
  };
  CHECK(paint(false, true));
  const auto suppress = [&] {
    list.clear();
    CHECK(!chart.layout({}, {dpi}));
    chart.paint(list, theme);
    CHECK(list.commands().empty() && list.image_uploads().empty());
    return true;
  };
  CHECK(suppress() && paint(true, true) && paint(false, true));
  const auto origin = chart.plot().origin;
  bounds.origin = {37.25F, 51.5F};
  CHECK(paint(false, true));
  CHECK(chart.plot().origin.x == origin.x + 17.25F && chart.plot().origin.y == origin.y - 32.5F);
  chart.request_upload();
  CHECK(paint(true, true) && chart.metrics().builds == cached.builds);
  chart.set_compact_uploads(false);
  CHECK(paint(true, false) && paint(false, false));
  CHECK(suppress() && paint(true, false) && paint(false, false));
  chart.set_compact_uploads(true);
  CHECK(paint(true, true));
  std::cout << "charts.compact scale=" << dpi << " rounds=30 baseline_bytes=" << baseline
            << " requested_bytes=" << bytes << " image_commands=" << commands << " renderer=none\n";
  return true;
}
} // namespace charts_compact_test

int main() {
  using charts_compact_test::run;
  return run(1) && run(1.5F) ? 0 : 1;
}
