#include "cgpui/ui/observation/attempt.hpp"

int main() {
  const cgpui::MissedAttempt record{{7}, 2, 3, 4, cgpui::AttemptStop::not_ready, 0};
  return record.window.value == 7 && record.max_entries == 128 ? 0 : 1;
}
