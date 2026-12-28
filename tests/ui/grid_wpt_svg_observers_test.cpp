#include "grid_wpt_values.hpp"

#include <array>
#include <iostream>

namespace {
using namespace cgpui;
using namespace grid_wpt;

void observers() {
  // Forward/cross-tree references, duplicate edges, a containment
  // cycle, a reentrant invalidation, and an unrelated resource.
  std::array<int, 5> visits{};
  SvgResourceObservers graph;
  std::vector<SvgResourceNode> nodes{
      {.id="item"}, {.owner=0, .references={"#edge"}},
      {.id="edge", .references={"url(#fill)", "#fill"}},
      {.id="fill", .references={"#item"}}, {.id="other"}};
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    nodes[i].on_invalidate = [&, i] {
      if (++visits[i] > 2 || (i == 2 && !graph.invalidate(0)))
        throw std::runtime_error("resource revisited during dispatch");
    };
  }
  graph = checked(SvgResourceObservers::bind(nodes));
  if (graph.resolve("#edge") != 2 || graph.resolve("url(#fill)") != 3 ||
      graph.resolve("https://example.test/#edge") || graph.invalidate(nodes.size()) ||
      !graph.invalidate(0) || visits != std::array{1, 1, 1, 1, 0} ||
      !graph.invalidate(1) || visits != std::array{2, 2, 2, 2, 0})
    throw std::runtime_error("incorrect SVG resource propagation");
  nodes[4].id = "item";
  if (SvgResourceObservers::bind(nodes)) throw std::runtime_error("duplicate SVG id");
  nodes[4].id.clear();
  nodes[3].references = {"#missing"};
  if (SvgResourceObservers::bind(nodes)) throw std::runtime_error("dangling SVG href");
  nodes[3].references.clear();
  nodes[2].owner = 2;
  if (SvgResourceObservers::bind(nodes)) throw std::runtime_error("invalid owner");
}

void exception_recovery() {
  int calls = 0;
  auto graph = checked(SvgResourceObservers::bind({{.on_invalidate=[&] {
    if (++calls == 1) throw std::runtime_error("interrupt");
  }}}));
  try { (void)graph.invalidate(0); } catch (const std::runtime_error&) {}
  if (!graph.invalidate(0) || calls != 2) throw std::runtime_error("stuck resource invalidation");
}

void retained_grid() {
  Request r{"crash", "svg-observers", "display:grid;grid-template-columns:80px;align-items:start", "b", "a"};
  r.boxes = {
      {"root", {{"frames", 2}, {"available_width", 320}}, "next"},
      {"", {{"svg", 1}, {"parent", 0}},
       R"svg(<svg width="60" height="25"><linearGradient id="ink" href="#host"><stop stop-color="red"/><stop offset="1" stop-color="blue"/></linearGradient><path id="p" d="M0 0H50V20H0Z" fill="url(#ink)"/></svg>)svg"},
      {"ink", {{"linearGradient", 1}, {"parent", 1}}, "#host"},
      {"p", {{"path", 1}, {"parent", 1}, {"horizontal", 50}, {"vertical", 20}}, "url(#ink)"},
      {"root", {{"div", 1}, {"parent", 0}}},
      {"host", {{"div", 1}, {"parent", 4}}},
      {"", {{"svg", 1}, {"parent", 5}},
       R"(<svg width="45" height="30"><defs><text><textPath href="#p">a</textPath></text></defs></svg>)"},
      {"", {{"defs", 1}, {"parent", 6}}},
      {"", {{"text", 1}, {"parent", 7}}},
      {"", {{"textPath", 1}, {"parent", 8}}, "#p"},
      {"next", {{"div", 1}, {"parent", 4}}, "a"}};
  if (evaluate(r) != "no crash") throw std::runtime_error("unexpected observer result");
  const auto reject = [](Request bad) {
    try { (void)evaluate(bad); } catch (const std::runtime_error&) { return; }
    throw std::runtime_error("accepted broken resource chain or missing mutation");
  };
  auto bad = r;
  bad.boxes[2].tracks = "#next";
  reject(bad);
  bad = r;
  bad.boxes[3].tracks = "url(#root)";
  reject(bad);
  bad = r;
  bad.boxes[9].tracks = "#missing";
  reject(bad);
  bad = r;
  bad.boxes[0].values["frames"] = 1;
  reject(bad);
  r.to.clear();
  reject(r);
}
} // namespace

int main() {
  try {
    observers();
    exception_recovery();
    retained_grid();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
