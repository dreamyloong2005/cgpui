#pragma once

#include <string_view>

namespace grid_break_panels {

// css/css-break/grid/grid-item-fragmentation, in source order. The host
// supplies a 50px column. Only the Grid and its green items are transcribed.
struct Flat {
  int id;
  std::string_view tracks;
  const char* items[3];
};

inline constexpr auto tall = "grid-template-rows:200px";
inline constexpr auto peers = "grid-template-columns:25px 25px;grid-template-rows:50px 100px";
inline constexpr Flat panels[] = {
    {1, "", {"min-height:200px"}},
    {2, "", {"height:50px", "height:150px;grid-row-start:1"}},
    {3, "grid-template-columns:auto auto", {"", "height:200px"}},
    {4, tall, {"height:100px;align-self:end"}},
    {5, tall, {"height:100px;margin-top:auto"}},
    {6, tall, {"height:100px;align-self:center"}},
    {7, tall, {"height:100px;margin:auto 0"}},
    {9, tall, {"margin-top:50px"}},
    {26, "grid-template:100px 100px / 50px;grid-template-areas:'a' 'b'",
        {"grid-area:a;margin-top:100px;height:100px", "grid-area:a;height:100px"}},
    {28, "grid-template:50px 100px / 50px", {"height:100px", "break-inside:avoid"}},
    {29, "grid-template:50px 100px / 25px 25px;grid-template-areas:'a a' 'b c'",
        {"grid-area:a;height:100px", "grid-area:b", "grid-area:c;break-inside:avoid"}},
    {32, peers, {"grid-column:1 / span 2", "break-before:avoid", "break-before:column"}},
    {33, peers, {"break-after:avoid", "break-after:column", "grid-column:1 / span 2"}},
    {34, peers, {"break-after:avoid", "break-after:avoid", "grid-column:1 / span 2;break-before:column"}},
};

} // namespace grid_break_panels
