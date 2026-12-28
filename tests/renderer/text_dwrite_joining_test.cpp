#include "text/text_dwrite_joining_win32_internal.hpp"

#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

bool planning() {
  constexpr std::wstring_view mixed = L"\u0712\u0712\u0732\u0860\u0741\u0712\u0712";
  const DWriteJoinBuffer buffer(mixed, {}, true);
  CHECK(buffer.text() == L"\u0712\u0712\u0732\u200d\u0860\u0741\u200d\u0712\u0712");
  constexpr UINT32 original[]{0, 1, 2, 3, 3, 4, 5, 5, 6, 7};
  for (UINT32 i = 0; i < buffer.text().size(); ++i) {
    CHECK(buffer.original(i) == original[i]);
    CHECK(buffer.inserted(i) == (i == 3 || i == 6));
  }
  CHECK(buffer.original(9) == mixed.size());
  constexpr FontFeature explicit_form[]{font_feature("fin3", 0)};
  CHECK(DWriteJoinBuffer(mixed, explicit_form, true).text().empty());
  CHECK(DWriteJoinBuffer(mixed, {}, false).text().empty());
  for (const auto* word : {L"\u0712\u0712\u0712", L"\u0860\u0712\u0860",
                           L"\u0712\u0712\u200c\u0860", L"\u0712\u0712\u200d\u0860",
                           L"\u0712\u0712\u0861", L"\u0867\u0712\u0712", L"\u0712\u0710\u0861",
                           L"\u0860\u0710\u0860", L"\u0712\u0710\u200c\u0860", L"\u0710\u0860"})
    CHECK(DWriteJoinBuffer(word, {}, true).text().empty());
  constexpr std::wstring_view alaph = L"\u0712\u0710\u0732\u0860\u0712\u0712";
  const DWriteJoinBuffer middle(alaph, {}, true);
  CHECK(middle.text() == L"\u0712\u0710\u0732\u200d\u200c\u0860\u200d\u0712\u0712");
  CHECK(middle.inserted(3) && middle.inserted(4) && !middle.inserted(5) && middle.inserted(6));
  CHECK(middle.original(3) == 3 && middle.original(4) == 3 && middle.original(5) == 3);
  CHECK(middle.original(9) == alaph.size());
  CHECK(DWriteJoinBuffer(alaph, explicit_form, true).text().empty());
  CHECK(DWriteJoinBuffer(L"\u0715\u0710\u0867", {}, true).text() == L"\u0715\u0710\u200d\u200c\u0867");
  std::wstring full(65530, L' ');
  full += L"\u0712\u0710\u0860";
  CHECK(DWriteJoinBuffer(full, {}, true).text().empty());
  constexpr FontFeature kern[]{font_feature("kern", 0)};
  const DWriteJoinBuffer joined(L"\u0712\u0712\u200d\u0860\u0712\u0712", kern, true);
  CHECK(joined.text() == L"\u0712\u0712\u200d\u0860\u200d\u0712\u0712");
  CHECK(!joined.inserted(2) && joined.inserted(4));
  std::wstring too_long(65531, L' ');
  too_long += L"\u0712\u0712\u0860";
  CHECK(DWriteJoinBuffer(too_long, {}, true).text().empty());
  return true;
}

bool placeholders() {
  constexpr std::wstring_view text = L"a\u200c\u200d\u0732";
  const DWriteCluster one{1,2,4,5};
  CHECK(one.join_placeholder(text, 7, 7, 0));
  CHECK(DWriteCluster{2,3,7,8}.join_placeholder(text, 9, 9, 0));
  CHECK(!one.join_placeholder(text, 7, 8, 0) && !one.join_placeholder(text, 0, 0, 0));
  CHECK(!one.join_placeholder(text, 7, 7, 0.5F) && !one.join_placeholder(L"a", 7, 7, 0));
  constexpr DWriteCluster others[]{{0,1,0,1}, {3,4,0,1}, {1,3,0,1}, {1,2,0,2}, {1,2,UINT32_MAX,0}};
  for (const auto& other : others)
    CHECK(!other.join_placeholder(text, 7, 7, 0));
  return true;
}

bool rejection() {
  const DWriteJoinBuffer buffer(L"\u0720\u0720\u0860", {}, true);
  CHECK(buffer.text() == L"\u0720\u0720\u200d\u0860");
  const std::vector<DWriteCluster> clusters{{0,2,0,1}, {2,3,1,2}, {3,4,2,3}};
  const std::vector<UINT16> ids{1,2,3};
  const std::vector<float> advances{12,0,18};
  CHECK(buffer.valid(clusters, advances, ids));
  CHECK(buffer.valid(std::vector<DWriteCluster>{{0,2,2,3},{2,3,1,2},{3,4,0,1}}, advances, ids));
  for (const std::vector<DWriteCluster>& wrong : std::vector<std::vector<DWriteCluster>>{
           {{0,3,0,2},{3,4,2,3}}, {{0,2,0,1},{2,4,1,3}}, {{0,2,0,1},{3,4,1,3}},
           {{0,2,0,1},{2,3,1,2},{3,4,1,2}}, {{0,2,0,1},{2,3,1,2},{3,4,2,4}}})
    CHECK(!buffer.valid(wrong, advances, ids));
  CHECK(!buffer.valid(clusters, std::vector<float>{12,1,18}, ids));
  CHECK(!buffer.valid(clusters, std::vector<float>{12,0,std::numeric_limits<float>::quiet_NaN()}, ids));
  CHECK(!buffer.valid(clusters, advances, std::vector<UINT16>{1,2,0}));
  CHECK(!buffer.valid(clusters, advances, std::vector<UINT16>{1,2}));
  CHECK(!buffer.valid(std::vector<DWriteCluster>{{0,2,0,1},{2,3,1,3},{3,4,3,4}},
                      std::vector<float>{12,0,0,18}, std::vector<UINT16>{1,2,2,3}));
  const DWriteJoinBuffer alaph(L"\u0712\u0710\u0860", {}, true);
  const std::vector<DWriteCluster> pair{{0,1,0,1},{1,2,1,2},{2,3,2,3},{3,4,3,4},{4,5,4,5}};
  const std::vector<UINT16> glyphs{1,2,3,3,4};
  CHECK(alaph.valid(pair, std::vector<float>{12,8,0,0,18}, glyphs));
  CHECK(!alaph.valid(pair, std::vector<float>{12,8,0,1,18}, glyphs));
  CHECK(!alaph.valid(std::vector<DWriteCluster>{{0,1,0,1},{1,2,1,2},{2,4,2,4},{4,5,4,5}},
                      std::vector<float>{12,8,0,0,18}, glyphs));
  return true;
}
} // namespace

int main() { return planning() && rejection() && placeholders() ? 0 : 1; }
