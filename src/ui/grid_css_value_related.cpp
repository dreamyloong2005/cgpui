#include "grid_css_baseline_internal.hpp"
#include "grid_css_display_value_internal.hpp"
#include "grid_css_value_internal.hpp"
#include "grid_math_internal.hpp"

namespace cgpui::grid_css {
namespace {

std::string keyword(Cursor& source, bool justify = false) {
  const auto baseline = baseline_position(source);
  if (baseline == GridContentBaseline::first) return "baseline";
  if (baseline == GridContentBaseline::last) return "last baseline";
  auto value = lower(source.next().text);
  if (justify && source.take("legacy")) return "legacy " + value;
  if (value == "safe" || value == "unsafe" || (value == "legacy" && !source.empty()))
    value += " " + lower(source.next().text);
  return value;
}

void edges(Cursor& source, Values& out, const Fields& fields) {
  const auto next = [&] {
    if (out.computed && fields.front() < padding_top) {
      if (source.at(Kind::function)) {
        const auto value = math_length(source, true);
        if (value.kind == Track::Kind::percentage && !value.calculation && !value.offset)
          return number(value.value) + "%";
        return size_text(value);
      }
      if (source.at(Kind::percent)) return number(source.next().value) + "%";
      if (source.at(Kind::dimension)) {
        const float multiplier = px_per_unit(source);
        return number(source.next().value * multiplier) + "px";
      }
    }
    return source.take("auto") ? std::string("auto") : value_size(source, out.computed);
  };
  if (fields.size() == 1) {
    out.set(fields.front(), source, next());
    return;
  }
  auto top = next();
  auto right = source.empty() ? top : next();
  if (fields.size() == 2) {
    out.set(fields.front(), source, std::move(top));
    out.set(fields.back(), source, std::move(right));
    return;
  }
  auto bottom = source.empty() ? top : next();
  auto left = source.empty() ? right : next();
  out.set(fields[0], source, std::move(top));
  out.set(fields[1], source, std::move(right));
  out.set(fields[2], source, std::move(bottom));
  out.set(fields[3], source, std::move(left));
}

} // namespace

std::string edges_text(const Values& v, const Fields& fields) {
  const auto& top = v.get(fields[0]);
  const auto& right = v.get(fields[1]);
  const auto& bottom = v.get(fields[2]);
  const auto& left = v.get(fields[3]);
  if (right != left) return top + " " + right + " " + bottom + " " + left;
  if (top != bottom) return top + " " + right + " " + bottom;
  return top == right ? top : top + " " + right;
}

void related_values(std::string_view name, Cursor& in, Values& out, const Fields& fields) {
  auto source = in;
  const auto first = fields.front();
  if (first >= overflow_x && first <= overflow_block) return overflow_values(in, out, fields);
  if (first == contain || first == container_type) {
    GridContainment value;
    containment(name, in, value);
    const bool compact = out.computed || source.is("strict") || source.is("content");
    out.set(first, in, first == contain ? containment_value(value, compact)
                                       : container_type_value(value.container_type));
    return;
  }
  if (first == display) {
    // Grid §7.2.6.1 also exposes computed track lists on non-Grid
    // elements. Querying a declaration must not require a Grid box.
    out.set(first, in, parse_display_value(in, DisplayUse::cssom));
    return;
  }
  const bool logical_size = first >= inline_size && first <= max_block_size;
  if (logical_size || first == align_self || first == justify_self || first >= item_order) {
    Item item;
    item_property(name, in, item);
    if (first == aspect_ratio) {
      out.set(first, in, ratio_value(source, out.computed));
      return;
    }
    if (first == widows || first == orphans) {
      const auto& b = item.placement.breaks;
      const auto limit = first == widows ? b.widows : b.orphans;
      if (!out.computed && source.at(Kind::function)) out.set(first, in, math_text(source));
      else out.set(first, in, std::to_string(limit.value_or(2)));
      return;
    }
    if (first == item_order || first == z_index) {
      if (!out.computed && source.at(Kind::function)) out.set(first, in, math_text(source));
      else out.set(first, in, first == z_index ? z_index_text(item.placement)
                                               : std::to_string(item.placement.order));
      return;
    }
    if (logical_size || first >= min_width) {
      out.set(first, in, source.at(Kind::ident) ? lower(source.next().text)
                                               : value_size(source, out.computed));
      return;
    }
    if (first >= margin_top) return edges(source, out, fields);
  } else {
    Container container{GridTemplate::css()};
    container_property(name, in, container);
  }
  auto value = keyword(source, first == justify_items);
  out.set(first, in, value);
  if (first == align_content && value.ends_with("baseline")) value = "start";
  if (fields.size() == 2)
    out.set(fields.back(), in, source.empty() ? value : keyword(source, fields.back() == justify_items));
}

} // namespace cgpui::grid_css
