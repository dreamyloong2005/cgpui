#include "element_flex_text_breaks_internal.hpp"

namespace cgpui::flex_detail {

bool ScriptBreaks::before(const TextGraphemeColumn& column) {
  const auto& spans = run_.script_runs;
  while (index_ < spans.size() && spans[index_].byte_end <= column.byte_start) ++index_;
  using Script = TextShapingScript;
  const auto script = index_ < spans.size() ? spans[index_].script : Script::common;
  // Allow breaks between ideographs and at the edge of an alphabetic
  // word. Common-script punctuation is not itself a letter boundary.
  const bool ideographic = script == Script::han || script == Script::hiragana ||
                           script == Script::katakana || script == Script::hangul;
  const bool alphabetic = script == Script::latin || script == Script::arabic ||
                          script == Script::hebrew || script == Script::devanagari ||
                          script == Script::syriac || script == Script::nko ||
                          script == Script::mandaic || script == Script::adlam;
  const bool opportunity = (ideographic && (ideographic_ || alphabetic_)) ||
                           (ideographic_ && alphabetic);
  ideographic_ = ideographic;
  alphabetic_ = alphabetic;
  return opportunity;
}

} // namespace cgpui::flex_detail
