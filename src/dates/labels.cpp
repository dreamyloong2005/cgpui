#include "picker_internal.hpp"

#include <array>

namespace cgpui {

std::string DatePicker::State::caption() const {
  constexpr std::array names{"January", "February", "March", "April", "May", "June",
                             "July", "August", "September", "October", "November", "December"};
  const auto year = std::to_string(cursor.year);
  return local(std::string(names[cursor.month - 1]) + " " + year,
               year + "年" + std::to_string(cursor.month) + "月");
}

std::string DatePicker::State::status() const {
  if (editor && editor->composing()) return local("Composing...", "正在输入…");
  switch (selection.error()) {
    case DateError::invalid:
      return local("Enter a valid date (YYYY-MM-DD)", "请输入有效日期，如 2024年2月29日");
    case DateError::out_of_bounds:
      return local("Date outside allowed range", "日期超出可选范围");
    case DateError::disabled: return local("Date unavailable", "该日期不可选");
    case DateError::crosses_disabled:
      return local("Range includes an unavailable day", "区间包含不可选日期");
    case DateError::reversed:
      return local("End precedes start", "结束日期不能早于开始日期");
    case DateError::none: break;
  }
  if (selection.anchor()) return local("Choose the end date", "请选择结束日期");
  if (editor) return local("Enter to apply   /   Esc to cancel", "回车确认   /   Esc 取消");
  if (count() == 2) return local("Choose the start date", "请选择开始日期");
  return local("Choose a date", "请选择日期");
}

} // namespace cgpui
