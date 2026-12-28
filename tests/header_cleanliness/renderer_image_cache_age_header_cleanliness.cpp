#include "cgpui/renderer/image_cache_age.hpp"
static_assert(cgpui::image_cache_idle_frames == 120 && !cgpui::image_cache_replay_due(10, 130));
static_assert(cgpui::image_cache_replay_due(10, 131));
static_assert(cgpui::image_cache_replay_due(10, 9));
int main() {}
