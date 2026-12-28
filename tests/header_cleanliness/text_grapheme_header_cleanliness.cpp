#include "cgpui/ui/detail/text_grapheme.hpp"

int main() { return cgpui::detail::next_grapheme_boundary("a", 0) == 1 ? 0 : 1; }
