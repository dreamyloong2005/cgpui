#pragma once

namespace cgpui_test {

struct CursiveSample {
  const char* name;
  const char* letter;
  const char* family;
};

inline constexpr CursiveSample cursive_samples[]{
    {"Arabic", "\u0628", "Segoe UI"},
    {"Syriac", "\u0712", "Segoe UI Historic"},
    {"NKo", "\u07d3", "Ebrima"},
    {"Mandaic", "\u0841", "Sans Serif Collection"},
    {"Adlam", "\U0001e92a", "Ebrima"},
};

} // namespace cgpui_test
