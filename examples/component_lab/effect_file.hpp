#pragma once

#include "cgpui/renderer/effect_program.hpp"
#include <filesystem>

namespace lab {
cgpui::Result<cgpui::EffectHandle> load_effect(const std::filesystem::path& file);
} // namespace lab
