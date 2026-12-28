#pragma once

namespace cgpui {

class Element;
struct Style;

// Widget builders must distinguish an implicit legacy zero from an
// explicitly non-shrinking CSS flex item.
void apply_flex_factors(Element& element, const Style& style);

} // namespace cgpui
