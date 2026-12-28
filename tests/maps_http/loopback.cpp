// scripts/dev/map_http_fixture.py supplies the origin and checks the wire.
#include "cgpui/maps/http.hpp"
#include "cgpui/maps/map.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui;

struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};

bool refresh(std::string origin) {
  using namespace std::chrono_literals;
  TestApp app;
  const auto window = app.open_window(WindowOptions{}.size(240, 180), std::make_unique<EmptyView>());
  maps::HttpGrant grant{origin + "live/", "Synthetic XYZ test tiles", 1, maps::TileAccess::loopback_test};
  maps::Map map({100}, std::make_shared<maps::HttpSource>(grant));
  // Centre the viewport inside 3/7/1. Any implicit prefetch is an extra GET.
  if (!map.camera().set({157.5, 74.01954}, 3)) return false;
  const auto frame = [&](int blue) {
    bool ready = false;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      ready = map.layout({{}, cx.viewport_size}, cx);
    });
    if (!ready || map.stats().visible != 1) return false;
    const auto deadline = std::chrono::steady_clock::now() + 8s;
    while (map.stats().jobs.active || map.stats().jobs.queued) {
      app.drain_task_completions();
      if (std::chrono::steady_clock::now() >= deadline) return false;
      std::this_thread::sleep_for(1ms);
    }
    PaintList list;
    map.paint(list, {});
    if (!map.visible_ready() || map.last_tile_draws().exact != 1 || map.last_tile_draws().fallback)
      return false;
    if (!blue) return list.image_uploads().empty();
    return list.image_uploads().size() == 1 && list.image_uploads().front()->bitmap.pixels.at(2) == blue;
  };
  if (!frame(64)) return false;
  app.advance_time(999);
  if (!frame(0) || map.stats().jobs.started != 1) return false;
  app.advance_time(1);
  return frame(208) && map.stats().jobs.started == 2 && map.stats().uploads == 2 &&
         map.stats().evicted == 1 && map.attribution() == grant.attribution;
}
} // namespace

int main(int argc, char** argv) try {
  using namespace cgpui::maps;
  if (argc != 2) return 2;
  for (std::string_view name : {"ok", "redirect", "wrong", "short", "forbidden",
                                "truncated", "overflow", "invalid", "missing", "last"}) {
    std::string url(argv[1]);
    url.append(name) += '/';
    const HttpSource source({url, "Synthetic XYZ test tiles", 60, TileAccess::loopback_test});
    const auto result = source.load({3, 7, 1}, {});
    const bool success = name == "ok" || name == "last";
    if (result.has_value() != success) {
      std::cerr << name << ": " << (result ? "unexpected image" : result.error()) << '\n';
      return 1;
    }
    if (success) {
      if (result->width != 256 || result->height != 256 || result->stride != 1024 ||
          result->pixels.size() != 256 * 1024) return 1;
      const auto& p = result->pixels;
      for (std::size_t i = 0; i < p.size(); i += 4)
        if (p[i] != 118 || p[i + 1] != 34 || p[i + 2] != 64 || p[i + 3] != 255) return 1;
    } else if (result.error().empty() || result.error().contains("127.0.0.1")) return 1;
    std::cout << name << ": " << (success ? "pixels verified" : result.error()) << '\n';
  }
  if (!refresh(argv[1])) return 1;
  std::cout << "map.http clock=TestApp ttl_ms=1000 requests=2 uploads=2 neighbours=0 blue=64,208\n";
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 2;
}
