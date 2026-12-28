#pragma once

#include "flex_wpt_crash_frames.hpp"
#include "flex_wpt_crash_format.hpp"
#include "flex_wpt_crash_fragmented.hpp"
#include "flex_wpt_crash_media.hpp"

namespace flex_wpt::crash_detail {

inline std::string document(std::istream& in, cgpui::LayoutInput input) {
  std::string op, trace;
  in >> op;
  if (op == "@frames") trace = frame_document(in, input);
  else if (op == "@edit") trace = edit_document(in, input);
  else if (op == "@format") trace = format_document(in, input);
  else if (op == "@media") trace = media_document(in, input);
  else if (op == "@fragment") trace = fragmented_document(in, input);
  else throw std::runtime_error("unknown document command");
  if (!(in >> std::ws).eof()) throw std::runtime_error("extra document operations");
  return trace;
}

} // namespace flex_wpt::crash_detail
