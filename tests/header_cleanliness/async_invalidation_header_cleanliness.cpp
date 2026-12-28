#include "cgpui/ui/observation/invalidation.hpp"

int main() {
  const cgpui::AsyncInvalidation request{{7}, cgpui::AsyncOrigin::timer, 3, 1,
                                         cgpui::DispatchInvalidation::layout, 4, 0};
  return request.window.value == 7 && request.max_entries == 128 && !request.order ? 0 : 1;
}
