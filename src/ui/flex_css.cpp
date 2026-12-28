#include "flex_css_internal.hpp"

#include <algorithm>

namespace cgpui {

Result<std::string> flex_css_value(std::string_view text, std::string_view property,
                                   GridCssContext context, bool computed) {
  try {
    auto fields = flex_css::expand(flex_css::canonical(property));
    auto block = flex_css::parse(text, context, computed);
    if (!block) return std::unexpected(std::move(block.error()));
    return block->read(fields);
  } catch (const flex_css::Failure& error) {
    return std::unexpected(flex_css::invalid(error));
  }
}

Result<std::string> flex_computed_value(std::span<const FlexCssRule> root_to_leaf,
                                         std::string_view property) {
  using namespace flex_css;
  if (root_to_leaf.empty())
    return std::unexpected(Error{ErrorCode::invalid_argument, "missing flex CSS subject"});
  try {
    const auto fields = expand(canonical(property));
    Block previous{.computed = true};
    bool parent_flex = false, hidden = false, item = false;
    for (const auto& rule : root_to_leaf) {
      if (rule.first_letter || rule.first_line) {
        if (rule.first_letter == rule.first_line || &rule == &root_to_leaf.front() || &rule != &root_to_leaf.back())
          throw Failure{0, "expected one final pseudo-element after its originating element"};
        // A flex/grid container does not establish a first formatted line.
        // Even on a block, neither pseudo can acquire Flex placement.
        const auto origin = previous.get(display);
        const bool applies = !hidden && (origin == "block" || origin == "inline-block" || origin == "flow-root");
        auto pseudo = parse("", rule.context, true, &previous, true);
        if (!pseudo) return std::unexpected(std::move(pseudo.error()));
        if (applies) {
          auto values = parse(rule.declarations, rule.context, true, &previous, true);
          if (!values) return std::unexpected(std::move(values.error()));
          pseudo->fields[visibility] = values->fields[visibility];
        }
        item = false;
        previous = std::move(*pseudo);
        break;
      }
      const auto* parent = &rule == &root_to_leaf.front() ? nullptr : &previous;
      auto current = parse(rule.declarations, rule.context, true, parent, true);
      if (!current) return std::unexpected(std::move(current.error()));
      auto box = current->get(display);
      auto pos = current->get(position);
      hidden |= box == "none";
      item = !hidden && parent_flex && box != "contents" && pos != "absolute" && pos != "fixed";
      if (box != "contents")
        parent_flex = box == "flex" || box == "inline-flex" || box == "grid" ||
            box == "inline-grid" || box == "-webkit-box" || box == "-webkit-inline-box";
      if (item) blockify(*current, true);
      previous = std::move(*current);
    }
    const auto result = previous.read(fields);
    // CSS Sizing §3.2: min-* auto resolves to zero outside flex/grid items.
    if (!item && result == "auto" && (fields.front() == min_width || fields.front() == min_height))
      return "0px";
    return result;
  } catch (const Failure& error) {
    return std::unexpected(invalid(error));
  }
}

Result<std::vector<std::string>> flex_css_longhands(std::string_view text, GridCssContext context) {
  auto block = flex_css::parse(text, context, false);
  if (!block) return std::unexpected(std::move(block.error()));
  std::vector<std::string> result;
  for (int i = 0; i < flex_css::count; ++i) {
    if (!block->fields[i].value.empty())
      result.emplace_back(flex_css::name_of(static_cast<flex_css::Field>(i)));
  }
  std::ranges::sort(result);
  return result;
}

Result<std::string> flex_css_text(std::string_view text, GridCssContext context) {
  using namespace flex_css;
  auto block = parse(text, context, false);
  if (!block) return std::unexpected(std::move(block.error()));
  std::vector<Field> ids;
  for (int i = 0; i < count; ++i)
    if (!block->fields[i].value.empty()) ids.push_back(static_cast<Field>(i));
  std::stable_sort(ids.begin(), ids.end(), [&](Field a, Field b) {
    return block->fields[a].offset < block->fields[b].offset;
  });
  std::string result;
  std::array<bool, count> done{};
  for (auto f : ids) {
    if (done[f]) continue;
    auto name = name_of(f);
    auto value = block->read({f});
    for (auto shorthand : {"flex", "flex-flow", "gap", "place-content"}) {
      const auto fields = expand(shorthand);
      if (std::ranges::find(fields, f) == fields.end()) continue;
      const auto combined = block->read(fields);
      if (combined.empty()) continue;
      value = combined;
      name = shorthand;
      for (auto k : fields) done[k] = true;
      break;
    }
    if (value.empty()) continue;
    if (!result.empty()) result += " ";
    result += name;
    result += ": " + value + (block->fields[f].important ? " !important;" : ";");
  }
  return result;
}

} // namespace cgpui
