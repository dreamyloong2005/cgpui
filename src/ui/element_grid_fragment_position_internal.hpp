#pragma once

#include "element_grid_fragment_spans_internal.hpp"

namespace cgpui::grid_detail {

bool splittable_track(const GridElement&, std::span<const FragmentItem>, GridFragmentainer, std::size_t, bool, bool);
Result<double> slice_stack(const FragmentAxis&, const FragmentItem&, const StyledElement&,
                           double position, FragmentWriter&);
Result<double> slice_block(const FragmentAxis&, const FragmentItem&, const StyledElement&,
                           double position, FragmentWriter&, bool stretch, bool rigid);

Result<double> place_track(const FragmentAxis&, const GridElement&, std::span<const FragmentItem>,
                           const FragmentSpans&, FragmentWriter&, bool growable = false);

Result<double> paginate_monolithic(const FragmentAxis&, const GridElement&, const GridLayout&,
                                   const FragmentSources&, const FragmentTracks&, double, FragmentWriter&);

} // namespace cgpui::grid_detail
