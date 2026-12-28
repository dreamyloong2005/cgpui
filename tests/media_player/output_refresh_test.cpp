#include "../../examples/media/scene.hpp"
#include "../media/session_output_fixture.hpp"
#include "output_feed.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

namespace {
using namespace session_output_fixture;
using output_fixture::Feed;
using lab::media::Scene;

bool refresh(Feed& feed) {
  Probe system, desk, other;
  cgpui::TestApp app;
  cgpui::FrameObserver observer(app);
  auto scene = std::make_unique<Scene>("clip", [](const auto& path, auto) {
    return std::make_unique<Clip>(path);
  }, factory(system), feed.source([&](Format f, std::string_view id) {
    return factory(id == "a" ? desk : other)(f);
  }));
  auto& session = scene->session;
  session.set_muted(true);
  auto w = app.open_window(cgpui::WindowOptions{}.size(640, 480), std::move(scene));
  const auto settle = [&](Phase phase) {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      const auto s = session.status();
      if (s.phase == phase && !s.needs_poll()) {
        w.draw_frame();
        return !w.root_view_as<Scene>()->ticking();
      }
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  const auto published = [&] { return feed.published.try_acquire_for(5s); };
  const auto shows = [&](std::string_view expected, bool enabled = true) {
    app.run_until_parked();
    const auto frame = observer.latest(w);
    for (const auto& node : frame->nodes)
      if (node.name == "Next audio output") return node.value == expected && node.enabled == enabled;
    return false;
  };
  CHECK(settle(Phase::paused) && published() && shows("System default"));
  const auto source = session.status().source;
  w.dispatch_keystroke({.key_code = 'D'});
  CHECK(settle(Phase::paused) && shows("Desk") && desk.attempts == 1 && desk.gain == 0);
  const auto generation = session.status().generation;
  // Same label at the old index, new label at the same ID. Skip draining
  // two notifications to exercise the single-slot handoff.
  const auto frames = [&] { return w.render_snapshot().present_count; };
  const auto before = frames();
  feed.send({{"b", "Desk"}, {"a", "Dock"}});
  CHECK(published());
  feed.send({{"b", "Desk"}, {"a", "Monitor"}});
  CHECK(published() && shows("Monitor") && frames() == before + 1);
  // Capture-only or volume notifications can invalidate an unchanged list.
  feed.send({{"b", "Desk"}, {"a", "Monitor"}});
  CHECK(published() && shows("Monitor") && frames() == before + 1);
  feed.send({{"b", "Monitor"}});
  CHECK(published());
  CHECK(shows("Missing  /  Monitor") && frames() == before + 2);
  CHECK(session.status().generation == generation);
  CHECK(system.attempts == 1 && !other.attempts && desk.attempts == 1 && !desk.released);
  desk.offline = true;
  w.dispatch_keystroke({.key_code = 'O'});
  CHECK(settle(Phase::failed) && session.status().output_lost && desk.attempts == 2);
  desk.offline = false;
  feed.send({{"a", "Restored"}, {"b", "Monitor"}});
  CHECK(published() && shows("Restored"));
  CHECK(session.status().generation == generation + 1 && session.status().output_lost && desk.attempts == 2);
  w.dispatch_keystroke({.key_code = 'O'});
  CHECK(settle(Phase::paused) && desk.attempts == 3 && !desk.starts && !other.attempts);
  CHECK(session.status().source == source && session.status().generation == generation + 2);
  feed.send({});
  CHECK(published() && shows("Missing  /  Restored"));
  w.dispatch_keystroke({.key_code = 'D'});
  CHECK(settle(Phase::paused) && system.attempts == 2 && shows("No audio outputs", false));
  // Reconnect the observer, never the playback stream.
  feed.send({{"b", "New"}}, true);
  const auto end = std::chrono::steady_clock::now() + 5s;
  while (!shows("List unavailable  /  System default", false)) {
    CHECK(std::chrono::steady_clock::now() < end);
    std::this_thread::sleep_for(1ms);
  }
  CHECK(published() && shows("System default") && feed.subscriptions == 2 && feed.retired == 1);
  CHECK(session.status().generation == generation + 3 && system.attempts == 2);
  w.dispatch_keystroke({.key_code = 'D'});
  CHECK(settle(Phase::paused) && shows("New") && other.attempts == 1 && !other.starts);
  feed.send({});
  CHECK(published()); // Tear down with this completion queued and the watcher blocked.
  return true;
}
} // namespace

int main() {
  Feed feed;
  return refresh(feed) && !feed.wrong_thread && feed.retired == 2 && feed.snapshots == 9 ? 0 : 1;
}
