#include "grid_css_value_internal.hpp"
#include "grid_css_legacy_internal.hpp"
#include "grid_css_page_break_internal.hpp"
#include "cgpui/ui/grid_display.hpp"

#include "grid_css_units_internal.hpp"
#include <utility>

namespace cgpui {
namespace {

using namespace grid_css;

// CSS-wide keywords are validated with initial values. The computed
// cascade applies inheritance after local shorthand expansion.
Token initial(std::string_view name, std::size_t offset) {
  if (name == "widows" || name == "orphans") return {Kind::number, offset, "2", 2, true};
  if (name.starts_with("overflow")) return {Kind::ident, offset, "visible"};
  if (name == "display") return {Kind::ident, offset, "inline"};
  if (name == "float" || name == "clear" || name == "contain") return {Kind::ident, offset, "none"};
  if (name == "vertical-align") return {Kind::ident, offset, "baseline"};
  if (name == "container-type") return {Kind::ident, offset, "normal"};
  if (name.starts_with("max-")) return {Kind::ident, offset, "none"};
  if (name == "order" || name.starts_with("margin") || name.starts_with("padding"))
    return {Kind::number, offset, "0", 0, true};
  if (name == "grid" || name == "grid-template" || name.starts_with("grid-template-"))
    return {Kind::ident, offset, "none"};
  if (name == "direction") return {Kind::ident, offset, "ltr"};
  if (name == "writing-mode") return {Kind::ident, offset, "horizontal-tb"};
  if (name == "text-orientation") return {Kind::ident, offset, "mixed"};
  if (name == "grid-auto-flow") return {Kind::ident, offset, "row"};
  if (name == "grid-lanes" || name == "grid-lanes-direction" || name == "grid-lanes-pack" ||
      name == "fit-tolerance") return {Kind::ident, offset, "normal"};
  if (name == "gap" || name.ends_with("-gap") || name.ends_with("-items") ||
      name.ends_with("-content")) return {Kind::ident, offset, "normal"};
  return {Kind::ident, offset, "auto"};
}

template <typename T>
Result<T> parse(std::string_view source, GridCssContext& context, T value,
                void (*property)(std::string_view, Cursor&, T&)) {
  try {
    const auto tokens = tokenize(source);
    prepare_units(context, tokens);
    // Only declaration-block precedence is applied here, not stylesheet
    // origins, layers or selector specificity.
    for (bool important : {false, true}) {
      std::span<const Token> remaining(tokens);
      while (!remaining.empty()) {
        const auto start = tokens.size() - remaining.size();
        auto block = next_declaration(remaining);
        const auto end = start + block.size();
        if (block.empty()) continue;
        const bool priority = is_important(block);
        if (priority != important) continue;
        if (priority) block = block.first(block.size() - 2);
        Cursor in(block, end < tokens.size() ? tokens[end].offset : source.size(), context);
        if (!in.at(Kind::ident)) in.fail("expected a property name");
        in.order = in.peek().offset;
        auto name = in.next().text;
        for (char& c : name) {
          if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        }
        in.expect(':');
        if (in.empty()) in.fail("missing property value");
        if (in.is("initial") || in.is("unset") || in.is("inherit") ||
            in.is("revert") || in.is("revert-layer")) {
          const auto& wide = in.next();
          const auto token = initial(name, wide.offset);
          Cursor replacement(std::span(&token, 1), token.offset, context);
          replacement.important = important;
          replacement.order = in.order;
          replacement.wide = wide.text;
          property(break_longhand(name), replacement, value);
          replacement.finish();
        } else if (const auto modern = break_longhand(name); modern != name) {
          const Token token{Kind::ident, in.peek().offset, expand_page_break(name, in)};
          Cursor replacement(std::span(&token, 1), token.offset, context);
          replacement.important = important;
          replacement.order = in.order;
          property(modern, replacement, value);
          replacement.finish();
        } else {
          in.important = important;
          property(name, in, value);
        }
        in.finish();
      }
    }
    return value;
  } catch (const Failure& e) {
    return std::unexpected(Error{ErrorCode::invalid_argument,
        "Grid CSS byte " + std::to_string(e.offset) + ": " + e.message});
  }
}

} // namespace

Result<grid_css::Values> grid_css::parse_values(std::string_view source, GridCssContext context,
                                              bool computed, const Values* parent) {
  auto values = parse(source, context, Values{.computed = computed}, value_property);
  if (values && computed) {
    if (parent) inherit_values(*values, *parent);
    resolve_legacy(*values, context, parent);
    resolve_logical_values(*values, context);
    resolve_repeat_profile(*values, context.profile);
  }
  return values;
}

Result<GridTemplate> parse_grid_template(std::string_view source, GridCssContext context) {
  auto c = parse(source, context, grid_css::Container{grid_css::initial_template(context)},
                 grid_css::container_property);
  if (!c) return std::unexpected(std::move(c.error()));
  c->grid.writing_mode = context.inherited_writing_mode;
  c->grid.rtl = context.inherited_rtl;
  c->grid.text_orientation = context.inherited_text_orientation;
  grid_css::resolve_display(*c, context);
  return std::move(c->grid);
}

Result<std::string> grid_item_display(std::string_view source) {
  GridCssContext context;
  return parse(source, context, std::string{"block"}, grid_css::item_display_property);
}

Result<GridPlacement> parse_grid_placement(std::string_view source, GridCssContext context) {
  auto item = parse(source, context, grid_css::Item{}, grid_css::item_property);
  if (!item) return std::unexpected(std::move(item.error()));
  return grid_css::resolve(std::move(*item));
}

} // namespace cgpui
