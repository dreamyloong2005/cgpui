#pragma once

#include "flex_wpt_classic_ink.hpp"
#include "flex_wpt_baselines_ink.hpp"
#include "flex_wpt_basis_ink.hpp"
#include "flex_wpt_forms_ink.hpp"
#include "flex_wpt_generated_ink.hpp"
#include "flex_wpt_overflow_ink.hpp"
#include "flex_wpt_scroll_matrix_ink.hpp"
#include "flex_wpt_scroll_text_ink.hpp"
#include "flex_wpt_line_runs_ink.hpp"
#include "flex_wpt_sizing_ink.hpp"
#include "flex_wpt_replaced_ink.hpp"
#include "flex_wpt_document_item_ink.hpp"
#include "flex_wpt_label_flow_ink.hpp"
#include "flex_wpt_figure_ink.hpp"

namespace flex_wpt::panel_detail {

inline std::optional<std::string> dispatch_flow(std::string_view mode, std::istringstream& in) {
  if (mode == "classic") return classic_panel(in);
  if (mode == "baselines") return baselines_panel(in);
  if (mode == "basis") return basis_panel(in);
  if (mode == "forms") return forms_panel(in);
  if (mode == "generated") return generated_panel(in);
  if (mode == "overflow") return overflow_panel(in);
  if (mode == "scroll_matrix") return scroll_matrix_panel(in);
  if (mode == "scroll_text") return scroll_text_panel(in);
  if (mode == "line_runs") return line_runs_panel(in);
  if (mode == "sizing") return sizing_panel(in);
  if (mode == "replaced") return replaced_panel(in);
  if (mode == "document_item") return document_item_panel(in);
  if (mode == "label_flow") return label_flow_panel(in);
  if (mode == "figure") return figure_panel(in);
  return std::nullopt;
}

} // namespace flex_wpt::panel_detail
