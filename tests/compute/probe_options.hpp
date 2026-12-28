#pragma once

#include "cases.hpp"
#include "../support/offscreen_probe_options.hpp"

namespace lab::compute {

bool valid_programs(const native_probe::ProbeOptions& options, const Programs& programs,
                    const cgpui::ComputeProgram::Handle& wrong);

} // namespace lab::compute
