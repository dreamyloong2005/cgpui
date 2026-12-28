#include "grid_wpt_transport.hpp"

#include <cstdlib>
#include <iostream>

namespace {

void smoke() {
  using namespace grid_wpt;
  const auto check = [](const Request& r, std::string_view wanted) {
    const auto got = evaluate(r);
    if (got != wanted) throw std::runtime_error("unexpected result: " + got);
  };
  check({"valid", "grid-template-columns",
         "grid-template-columns:minmax(calc(-0.5em + 10px), min-content)"}, "accepted");
  check({"valid", "grid-column", "grid-column:span calc(sibling-index() - 2)"}, "accepted");
  check({"invalid", "grid-column", "grid-column:span -1"}, "auto");
  check({"cssom", "grid-auto-flow", "grid-auto-flow:auto", "", "computed"}, "0\x1e\x1e");
  check({"cssom", "unknown", "unknown:auto", "", "computed"}, "missing\x1e\x1e");
  check({"invalid", "grid-auto-columns", "grid-auto-columns:1fr 2fr repeat(2, 3px)"}, "auto");
  Request tracks{"computed", "grid-template-columns", "grid-template-columns:repeat(2, 2em)"};
  tracks.boxes = {{"display:block"}};
  tracks.roundtrip = true;
  check(tracks, "repeat(2, 32px)");
  tracks.kind = "cssom";
  tracks.underlying = "computed";
  check(tracks, "1\x1erepeat(2, 32px)\x1erepeat(2, 32px)");
  tracks.boxes.front().css = "display:inline-grid";
  for (const auto* method : {"computed", "cssom"}) {
    tracks.kind = method;
    try { (void)evaluate(tracks); }
    catch (const std::runtime_error& e) {
      if (std::string_view(e.what()) == "Grid target requires used tracks") continue;
      throw;
    }
    throw std::runtime_error("fixture display was ignored");
  }
  Request text{"resolved", "grid-template-columns", "grid-template-columns:min-content"};
  text.boxes = {{}, {"", {{"min_content", 20}, {"max_content", 50}, {"line_height", 10}}}};
  check(text, "20px");
  text.kind = "crash";
  check(text, "no crash");
  text.property = "unregistered-mutation";
  bool rejected = false;
  try { (void)evaluate(text); }
  catch (const std::runtime_error& e) { rejected = std::string_view(e.what()) == "unknown Grid crash host"; }
  if (!rejected) throw std::runtime_error("unhandled crash mutation reached generic layout");
  Request hit{"hit", "", "display:grid"};
  hit.boxes = {{"", {{"width", 260}, {"hit_x", 40}, {"hit_y", 60}}},
               {"", {{"height", 40}, {"float_host", 1}, {"child_count", 1}}},
               {"", {{"width_percent", 30}, {"height", 130}}},
               {"", {{"height", 80}}}};
  check(hit, "4");
  hit.boxes[1].values["z"] = 2;
  check(hit, "3");
  // A reversed wrap exports the first baseline from the last source line.
  Box flex{"", {{"flex_count", 3}, {"width", 50}, {"reverse_lines", 1},
                 {"cross_gap", 5}, {"inline_0", 20}, {"block_0", 10},
                 {"inline_1", 30}, {"block_1", 30}, {"group_1", 1}, {"before_1", 2},
                 {"inline_2", 10}, {"block_2", 15}}};
  const auto lines = flex_metrics(flex);
  if (lines.get("baseline_y") != 15 || lines.get("last_baseline_y") != 52 ||
      lines.get("line_height") != 52)
    throw std::runtime_error("incorrect flex baseline synthesis");
  Request nested{"resolved", "grid-template-rows", "grid-template-rows:max-content"};
  nested.boxes = {{}, flex};
  check(nested, "52px");
  check({"assigned", "grid-template-columns", "", "grid-template-columns:12px\x1e"
         "grid-template-columns:-5px", "specified"}, "12px");
  check({"animation", "grid-template-columns", "grid-template-columns:10px",
         "grid-template-columns:30px", "", 0.5F}, "20px");
  std::istringstream sample(
      "0 specified 67726964 677269643a6e6f6e65 - - 0 1 0 0 16 16 8 8 0 0 1 1 0 0 1 - - 0\n");
  std::ostringstream result;
  if (run(sample, result) || result.str() != "0 ok 6e6f6e65\n")
    throw std::runtime_error("broken adapter: " + result.str());
}

} // namespace

int main(int argc, char** argv) {
  try {
    if (const auto* path = std::getenv("CGPUI_GRID_WPT"))
      return grid_wpt::run_file(path, argc > 0 ? argv[0] : nullptr);
    smoke();
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 2;
  }
}
