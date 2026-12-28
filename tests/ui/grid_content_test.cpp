#include "cgpui/ui/grid_content.hpp"

#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <iostream>
#include <stdexcept>

int main() {
  using namespace cgpui;
  try {
    std::vector<GridContent> content;
    content.emplace_back("   a");
    content.emplace_back("b \n");
    content.emplace_back(" c ");
    auto child = std::make_unique<StyledElement>(Style{});
    auto* original = child.get();
    content.emplace_back(std::move(child));
    content.emplace_back("\t ");
    content.emplace_back("\xc2\xa0");
    auto items = make_grid_items(std::move(content)).value();
    if (items.size() != 3 || items[1].get() != original ||
        dynamic_cast<const LabelElement&>(*items[0]).text() != "ab c" ||
        dynamic_cast<const LabelElement&>(*items[2]).text() != "\xc2\xa0")
      throw std::runtime_error("wrong anonymous item sequence");

    content.clear();
    content.emplace_back(" \n\t ");
    content.emplace_back(std::make_unique<StyledElement>(Style{}));
    content.emplace_back("A");
    content.emplace_back("B");
    content.emplace_back(std::make_unique<StyledElement>(Style{}));
    content.emplace_back(" ");
    auto boxes = make_grid_items(std::move(content), [](std::string text) -> AnyElement {
      if (text != "AB") throw std::runtime_error("factory received uncollapsed content");
      auto box = std::make_unique<StyledElement>(Style{});
      box->set_grid_placement(parse_grid_placement("grid-column:1;order:-1").value());
      return box;
    }).value();
    GridElement grid(parse_grid_template("display:grid;grid:10px / 10px 20px 30px").value(),
                     {}, std::move(boxes));
    (void)grid.layout({});
    if (grid.children().size() != 3 || grid.children()[1]->layout_bounds()->origin.x != 10 ||
        grid.children()[2]->layout_bounds()->origin.x != 30)
      throw std::runtime_error("anonymous placement was not automatic");

    content.clear();
    content.emplace_back("\n \t");
    content.emplace_back(std::make_unique<StyledElement>(Style{}));
    content.emplace_back(" \t");
    content.emplace_back("x \n");
    content.emplace_back(" y ");
    content.emplace_back(std::make_unique<StyledElement>(Style{}));
    content.emplace_back(" \n");
    auto pre = make_grid_items(std::move(content), {}, GridWhiteSpace::pre).value();
    if (pre.size() != 3 || dynamic_cast<const LabelElement&>(*pre[1]).text() != " \tx \n y ")
      throw std::runtime_error("pre must preserve joined text but omit anonymous whitespace items");

    content.clear();
    content.emplace_back("text");
    if (make_grid_items(std::move(content), [](std::string) { return AnyElement{}; }))
      throw std::runtime_error("missing text factory result silently discarded");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
