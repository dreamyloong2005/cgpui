#include "flex_css_internal.hpp"
#include "grid_css_units_internal.hpp"

#include <optional>

namespace cgpui::flex_css {
namespace {

bool inheritable(Field f) {
  return f == visibility || f == bidi || f == writing_mode || f == text_orientation;
}

void declaration(Cursor& in, Block& out, const Block* parent) {
  if (!in.at(Kind::ident)) in.fail("expected property");
  in.order = in.peek().offset;
  const auto name = canonical(in.next().text);
  in.expect(':');
  if (in.empty()) in.fail("missing value");
  if (in.is("inherit") || in.is("initial") || in.is("unset") ||
      in.is("revert") || in.is("revert-layer")) {
    const auto wide = lower(in.next().text);
    in.wide = wide;
    for (Field f : expand(name)) {
      const bool inherit = wide == "inherit" || (wide != "initial" && inheritable(f));
      const auto value = inherit && parent ? parent->get(f) : Block{.computed = true}.get(f);
      out.set(f, in, value);
    }
  } else if (!out.computed && in.at(Kind::function) && grid_css::equal(in.peek().text, "var")) {
    in.next();
    if (!in.at(Kind::ident) || !in.peek().text.starts_with("--") || in.peek().text.size() < 3)
      in.fail("expected custom property name");
    const auto expression = "var(" + grid_css::escape(in.next().text) + ")";
    in.expect(')');
    const auto list = expand(name);
    for (Field f : list) {
      out.set(f, in, expression);
      if (list.size() > 1) out.fields[f].pending = name;
    }
  } else {
    property(name, in, out);
  }
  in.finish();
}

} // namespace

Error invalid(const Failure& failure) {
  return {ErrorCode::invalid_argument,
          "Flex CSS byte " + std::to_string(failure.offset) + ": " + failure.message};
}

std::string keyframe(std::string_view source, GridCssContext context, const Block& parent, Field field) {
  // Parse exactly one value: the declaration-list path accepts priorities
  // and subsequent declarations, neither of which is a keyframe value.
  const auto tokens = grid_css::tokenize(source);
  inherit_axes(context, parent);
  grid_css::prepare_units(context, tokens);
  Cursor in(tokens, source.size(), context);
  Block out{.computed = true};
  declaration(in, out, &parent);
  return out.get(field);
}

Result<Block> parse(std::string_view source, GridCssContext context, bool computed,
                    const Block* parent, bool recover) {
  try {
    const auto tokens = grid_css::tokenize(source);
    std::optional<Block> root;
    if (parent) inherit_axes(context, *parent);
    else if (computed) parent = &root.emplace(root_style(context));
    grid_css::prepare_units(context, tokens);
    Block out{.computed = computed};
    if (computed && parent) {
      for (Field f : {visibility, bidi, writing_mode, text_orientation})
        out.fields[f].value = parent->get(f);
    }
    // Fully validate a local shorthand before committing its longhands.
    for (bool priority : {false, true}) {
      std::span<const grid_css::Token> remaining(tokens);
      while (!remaining.empty()) {
        auto block = grid_css::next_declaration(remaining);
        if (block.empty() || grid_css::is_important(block) != priority) continue;
        if (priority) block = block.first(block.size() - 2);
        Cursor in(block, remaining.empty() ? source.size() : remaining.front().offset, context);
        in.important = priority;
        if (!recover) {
          declaration(in, out, parent);
        } else {
          auto next = out;
          try {
            declaration(in, next, parent);
            out = std::move(next);
          } catch (const Failure&) {
            // CSSOM skips this invalid declaration, including a partially parsed shorthand.
          }
        }
      }
    }
    if (computed) blockify(out, false);
    return out;
  } catch (const Failure& error) {
    return std::unexpected(invalid(error));
  }
}

} // namespace cgpui::flex_css
