#include "selection_fixture.hpp"

#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace selection_fixture;

std::string url(unsigned page) { return "https://example.invalid/page/" + std::to_string(page + 1); }

struct Links final : search_fixture::Provider {
  using Provider::Provider;
  PdfResult<std::string> text(std::uint32_t page, std::stop_token) override {
    search_fixture::Call call(*trace);
    return "See " + url(page);
  }
  PdfResult<std::vector<PdfLink>> links(std::uint32_t page, std::stop_token stop) override {
    search_fixture::Call call(*trace);
    trace->extract(stop); // Can return a valid URI after cancellation.
    if (page >= pages) trace->violated = true;
    if (path == "failure") return std::unexpected(PdfError::io);
    std::vector<PdfLink> items{{glyphs[0], url(page)}};
    // A valid first hit must not short-circuit ambiguity or resource checks.
    if (path == "overlap") items.push_back({glyphs[0], url(page + 1)});
    else if (path == "count" || path == "many")
      items.resize(path == "count" ? 2048 : 2049, {glyphs[1], url(page)});
    else if (path == "long") items.push_back({glyphs[1], std::string(8192, 'x')});
    else if (path == "budget" || path == "over") {
      // 127 full entries plus two sharing the last 8192 bytes, including both NULs.
      items.resize(128, {glyphs[1], std::string(8191, 'x')});
      const auto rest = 8192 - items.front().uri.size() - 2;
      items.push_back({glyphs[1], std::string(rest + (path == "over"), 'x')});
    } else {
      items.push_back({glyphs[1], "http://example.invalid/untrusted"});
      items.push_back({glyphs[2], url(page)});
    }
    return items;
  }
};
} // namespace

int main() {
  using namespace selection_fixture;
  using enum LinkPhase;
  auto log = std::make_shared<Trace>();
  Rig t{.log = log, .reader = Reader{{951}, [log] { return std::make_unique<Links>(log); }}};
  auto& r = t.reader;
  const auto phase = [&] { return r.status().links.phase; };
  const auto clear = [&] { return phase() == idle && r.pending_link().empty(); };
  const auto open = [&](const char* path) {
    const auto reads = log->reads.load();
    r.open(path);
    return clear() && t.update() && clear() && log->reads == reads;
  };
  const auto inspect = [&](Point point, LinkPhase expected, unsigned page = 0) {
    if (!r.inspect_link(point) || phase() != checking || !r.pending_link().empty()) return false;
    if (!t.update() || phase() != expected || r.status().links.page != page ||
        !r.status().error.empty() || t.app.opened_url()) return false;
    return expected == confirm ? r.pending_link() == url(page) : r.pending_link().empty();
  };
  const auto hold = [&] {
    log->arm(1);
    if (!r.inspect_link(t.at(0))) return false;
    t.win.draw_frame();
    return t.until([&] { return log->blocked.load(); }) && !log->stopped &&
           phase() == checking && r.pending_link().empty();
  };

  CHECK(!r.inspect_link({170, 175}) && open("three"));
  CHECK(!r.inspect_link({21, 50})); // In the viewport but outside the paper.
  CHECK(!r.inspect_link({std::numeric_limits<float>::quiet_NaN(), 42}) && !log->reads);
  CHECK(inspect(t.at(0), confirm));
  CHECK(r.find(r.pending_link()) && clear() && t.update());
  CHECK(r.status().search.phase == SearchPhase::match && r.status().search.byte_offset == 4);
  CHECK(inspect(t.at(0), confirm));
  CHECK(r.zoom_by(1) && clear() && t.update());
  t.button(true, t.at(0));
  CHECK(t.win.input_state().pointer_captured && !r.inspect_link(t.at(0)));
  t.button(false, t.at(0));
  CHECK(t.update());
  for (int turn = 0; turn < 4; ++turn) {
    CHECK(r.status().rotation == turn * 90 && inspect(t.at(1), blocked));
    CHECK(inspect(t.at(3), no_link) && inspect(t.at(0), confirm));
    r.rotate();
    CHECK(clear() && !r.inspect_link(t.at(0)) && t.update());
  }

  r.reset_view();
  r.set_continuous(true);
  CHECK(r.zoom_by(-2) && r.go_to(1) && t.update() && t.view.pages.size() == 3);
  const auto& pages = t.view.pages;
  CHECK(!r.inspect_link(glyph(pages.front(), 0))); // Cropped part of page 1.
  CHECK(inspect(glyph(pages.front(), 2), confirm, 0));
  CHECK(inspect(glyph(pages.back(), 0), confirm, 2) && r.status().page == 1);
  CHECK(r.scroll_by(12) && clear() && t.update());
  CHECK(inspect(t.at(0), confirm, 1) && r.go_to(2) && clear() && t.update());

  CHECK(open("three") && hold());
  r.clear_link();
  CHECK(log->stopped && clear() && r.inspect_link(t.at(1)));
  t.win.draw_frame();
  log->resume.release();
  CHECK(t.until([&] { return phase() == blocked; }) && t.settle() && r.pending_link().empty());
  CHECK(hold());
  t.view.hidden = true;
  t.win.draw_frame();
  CHECK(log->stopped && clear());
  log->resume.release();
  CHECK(t.until([&] { return t.drained(); }) && clear());
  t.view.hidden = false;
  CHECK(t.update() && hold());
  r.open("overlap");
  CHECK(log->stopped && clear());
  t.win.draw_frame();
  log->resume.release();
  CHECK(t.settle() && clear() && inspect(t.at(0), blocked));

  for (const auto* path : {"many", "long", "over", "failure"}) {
    CHECK(open(path) && inspect(t.at(0), error));
    CHECK(!r.status().links.error.empty() && r.status().ready);
  }
  for (const auto* path : {"count", "budget"}) CHECK(open(path) && inspect(t.at(0), confirm));
  r.close();
  CHECK(clear() && !r.inspect_link({170, 175}));
  t.win.draw_frame();
  CHECK(t.until([&] { return t.drained(); }) && !log->violated && !t.app.opened_url());
  return 0;
}
