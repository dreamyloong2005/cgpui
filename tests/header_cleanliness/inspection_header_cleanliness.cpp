#include "cgpui/devtools/inspection.hpp"

#include <type_traits>

static_assert(!std::is_copy_constructible_v<cgpui::devtools::InspectionSession>);
static_assert(!std::is_move_constructible_v<cgpui::devtools::InspectionSession>);

int main() { return 0; }
