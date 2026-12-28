#include "flex_wpt_boxes.hpp"
#include "flex_wpt_crash.hpp"
#include "flex_wpt_hit.hpp"
#include "flex_wpt_manual.hpp"
#include "flex_wpt_paint.hpp"
#include "flex_wpt_panel.hpp"
#include "flex_wpt_position.hpp"
#include "flex_wpt_print.hpp"
#include "flex_wpt_relayout.hpp"
#include "flex_wpt_runs.hpp"
#include "flex_wpt_scroll.hpp"
#include "flex_wpt_stack.hpp"
#include "flex_wpt_visual.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
std::string hex(std::string_view text) {
  constexpr std::string_view digits = "0123456789abcdef";
  std::string result;
  for (unsigned char c : text) {
    result.push_back(digits[c / 16]);
    result.push_back(digits[c % 16]);
  }
  return result.empty() ? "-" : result;
}

int run(std::istream& in, std::ostream& out) {
  std::string line;
  std::size_t index = 0;
  while (std::getline(in, line)) {
    std::istringstream input(line);
    std::size_t id;
    std::string kind, request;
    if (!(input >> id >> kind) || id != index++ || !std::getline(input, request)) return 2;
    try {
      if (kind != "css" && kind != "layout" && kind != "relayout" && kind != "crash" && kind != "runs" &&
          kind != "hit" && kind != "scroll" && kind != "print" && kind != "paint" &&
          kind != "visual" && kind != "manual" && kind != "stack" && kind != "panel" && kind != "position") return 3;
      auto value = kind == "css" ? flex_wpt::css_query(request)
                 : kind == "print" ? flex_wpt::print_query(request)
                 : kind == "paint" ? flex_wpt::paint_query(request)
                 : kind == "panel" ? flex_wpt::panel_detail::query(request)
                 : kind == "position" ? flex_wpt::position_query(request)
                 : kind == "stack" ? flex_wpt::stack_query(request)
                 : kind == "visual" ? flex_wpt::visual_query(request)
                 : kind == "manual" ? flex_wpt::manual_query(request)
                 : kind == "runs" ? flex_wpt::runs_query(request)
                 : kind == "hit" ? flex_wpt::hit_query(request)
                 : kind == "scroll" ? flex_wpt::scroll_query(request)
                 : kind == "crash" ? flex_wpt::crash_query(request)
                 : kind == "relayout" ? flex_wpt::relayout_query(request)
                 : flex_wpt::layout_query(request);
      out << id << " ok " << hex(value) << '\n';
    } catch (const std::exception& ex) {
      out << id << " error " << hex(ex.what()) << '\n';
    }
  }
  return out && index && in.eof() ? 0 : 4;
}
} // namespace

int main() {
  const char* source = std::getenv("CGPUI_FLEX_WPT");
  if (!source) {
    // An offline invocation tests transport, never the full WPT inventory.
    std::istringstream input("0 layout -1 -1 - 1 1 width 100 666c65782d67726f773a2e35 0 0\n");
    std::ostringstream out;
    if (run(input, out)) return 5;
    return out.str() == "0 ok " + hex("0 0 100 0 0 0 50 0 ") + "\n" ? 0 : 6;
  }
  std::ifstream input{std::filesystem::path(source)};
  std::ofstream out(std::filesystem::path(source).parent_path() / "report.txt");
  if (!input || !out) return 1;
  return run(input, out);
}
