#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

void containment(std::string_view name, Cursor& in, GridContainment& value) {
  using Size = GridSizeContainment;
  if (name == "container-type") {
    if (in.take("normal")) value.container_type = Size::none;
    else if (in.take("size")) value.container_type = Size::size;
    else if (in.take("inline-size")) value.container_type = Size::inline_size;
    else in.fail("unsupported container type");
    return;
  }
  value = {.container_type=value.container_type};
  if (in.take("none")) return;
  const bool strict = in.take("strict");
  if (strict || in.take("content")) {
    if (strict) value.size = Size::size;
    value.layout = value.paint = value.style = true;
    return;
  }
  do {
    if (value.size == Size::none && in.take("size")) value.size = Size::size;
    else if (value.size == Size::none && in.take("inline-size")) value.size = Size::inline_size;
    else if (!value.layout && in.take("layout")) value.layout = true;
    else if (!value.paint && in.take("paint")) value.paint = true;
    else if (!value.style && in.take("style")) value.style = true;
    else in.fail("conflicting or unknown containment keyword");
  } while (!in.empty());
}

} // namespace cgpui::grid_css
