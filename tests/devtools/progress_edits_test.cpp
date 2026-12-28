#include "../../examples/inspector/live_progress.hpp"
#include "../../examples/inspector/progress_edits.hpp"
#include "../../examples/component_lab/progress.hpp"
#include "../renderer-neutral/effect_fixture.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace {
using namespace cgpui;
using namespace cgpui::devtools;
using namespace inspector;
using enum EditAction;

struct Host final : View {
  WindowRuntime* runtime{};
  AnyElement render(ViewContext& cx) override { runtime = &cx.runtime; return {}; }
  void paint(PaintList&, Size) override {}
};

bool subsets() {
  // Every combination of optional groups must export a sparse, valid patch.
  for (unsigned bits = 0; bits != 64; ++bits) {
    ProgressEdits edits;
    for (unsigned i = 0; i != 6; ++i) {
      if (bits & (1u << i)) {
        if (!edits.change(i, i == 4 ? previous : next)) return false;
      }
      if (edits.changed(i) != bool(bits & (1u << i))) return false;
    }
    const auto parsed = parse_live_config(edits.diff(), LiveProgress::schema());
    if (!parsed || parsed->controls || parsed->parameters.contains("fill") != bool(bits & 1) ||
        parsed->parameters.contains("track") != bool(bits & 2) || parsed->colors.contains("demo.surface") != bool(bits & 4) ||
        parsed->spacing.contains("demo.gap") != bool(bits & 8) || parsed->layout.contains("demo/slider") != bool(bits & 16) ||
        parsed->layout.contains("demo/hint") != bool(bits & 32)) return false;
  }
  return true;
}
} // namespace

int main() {
  if (!subsets()) return 1;
  ProgressEdits edits;
  if (edits.change(6, next) || edits.change(4, next) || edits.change(2, export_diff) ||
      edits.change(0, reset) || edits.can_undo() || edits.dirty()) return 2;
  for (int i = 0; i != 80; ++i) if (!edits.change(5, next)) return 3;
  for (int i = 0; i != 32; ++i) if (!edits.change(0, undo)) return 4;
  if (edits.change(5, undo) || edits.dirty() || edits.can_undo()) return 5;

  TestApp app;
  auto host = app.open_window({}, std::make_unique<Host>());
  host.draw_frame();
  auto& runtime = *host.root_view_as<Host>()->runtime;
  FrameObserver observer(runtime);
  auto a = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  auto b = app.open_window(WindowOptions{}.size(400, 240), std::make_unique<lab::Progress>());
  b.root_view_as<lab::Progress>()->set_percent(75);
  runtime.set_window_theme(b.runtime_id(), Theme{}.set_spacing(theme_token("demo.gap"), 4));
  LiveProgress live(runtime.app_theme());
  const auto save = [&](std::uint64_t revision, std::string_view json, EffectHandle candidate = {}) {
    return live.apply(runtime, observer, {revision, parse_live_config(json, live.schema())}, candidate);
  };
  constexpr auto original = R"({"schema":1,"scene":"progress","parameters":{"fill":"#AB12CD"},
      "theme":{"spacing":{"demo.gap":23.5}},"layout":{"demo/slider":{"width":98,"action":"fine-adjust"}}})";
  if (save(2, original) != Commit::applied) return 6;
  edits.bind(live);
  if (edits.value(0) != "#AB12CD" || edits.value(3) != "23.5" || edits.value(4) != "98" ||
      !edits.change(0, next) || !edits.change(0, previous) || edits.dirty()) return 7;
  if (!edits.change(3, next) || edits.change(3, next) || !edits.change(4, previous) ||
      edits.change(4, previous) || !edits.change(5, previous)) return 8;
  const auto diff = parse_live_config(edits.diff(), live.schema());
  if (!diff || diff->spacing.at("demo.gap") != 24 || diff->layout.at("demo/slider").width != 96 ||
      diff->layout.at("demo/slider").action || diff->layout.at("demo/hint").visible != false) return 9;
  edits.publish(live, runtime, observer);
  const auto edited = observer.latest(a), other = observer.latest(b);
  if (!edited || !other || edited->resource_revision != 2 || other->resource_revision != 2 ||
      edited->nodes.at(2).bounds->size.width != 96 || edited->nodes.at(2).bounds->origin.y != 162 ||
      other->nodes.at(2).bounds->origin.y != 142 || other->nodes.at(2).value != "75%") return 10;
  const auto program = EffectProgram::load(effect_test::package());
  if (!program || save(3, original, *program) != Commit::rejected || !live.error() ||
      save(1, "{") != Commit::stale || observer.latest(a) != edited) return 11;
  if (!edits.change(0, reset) || edits.dirty()) return 12;
  edits.publish(live, runtime, observer);
  if (!live.error() || live.revision() != 2 || observer.latest(a)->nodes.at(2).bounds->size.width != 98 ||
      !edits.change(0, undo) || !edits.dirty()) return 13;
  edits.publish(live, runtime, observer);
  if (save(4, original) != Commit::unchanged || live.error() ||
      observer.latest(a)->nodes.at(2).bounds->size.width != 96) return 14;
  constexpr auto swapped = R"({"schema":1,"scene":"progress","controls":{"key":"demo/controls",
    "type":"row","children":[{"key":"demo/slider","type":"number"},{"key":"demo/value","type":"slider"}]}})";
  if (save(5, swapped) != Commit::applied) return 15;
  const auto fresh = observer.latest(a);
  edits.publish(live, runtime, observer); // a stale history cannot change a new source
  if (observer.latest(a) != fresh) return 16;
  edits.bind(live);
  if (edits.dirty() || edits.can_undo() || edits.available(4) || edits.change(4, previous) ||
      !edits.change(3, next) || edits.diff().contains("slider")) return 17;
  edits.publish(live, runtime, observer);
  return observer.latest(a)->resource_revision == 5 && live.revision() == 5 ? 0 : 18;
}
