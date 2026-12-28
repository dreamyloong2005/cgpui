#include "cgpui/devtools/live_config.hpp"

#include <string>

int main() {
  using namespace cgpui::devtools;
  LiveSchema rules{.scene = "sample", .layout = {
      {.key = "x", .width = WidthRange{96, 200}, .actions = {"fine"}},
      {.key = "y", .width = WidthRange{96, 200}, .actions = {"fine"}},
      {.key = "hint", .visibility = true}}};
  auto parse = [&](const std::string& controls) {
    return parse_live_config(R"({"schema":1,"scene":"sample","controls":)" + controls + "}", rules);
  };
  const std::string empty = R"({"key":"group","type":"row","children":[]})";
  if (parse(empty)) return 1;
  rules.controls = ControlsField{"group", {"x", "y"}, 12};
  const auto cleared = parse(empty);
  if (!cleared || cleared->controls != ControlsOverride{.key = "group"} ||
      *cleared == LivePatch{} || parse(R"({"children":[],"gap":8,"key":"group","type":"row"})") != *cleared)
    return 2;

  const std::string row = R"({"key":"group","type":"row","gap":0,
      "children":[{"key":"x","type":"slider"},{"type":"number","key":"y"}]})";
  const auto pair = parse(row);
  if (!pair || pair->controls != ControlsOverride{.key = "group", .gap = 0, .children = {{"x"}, {"y", true}}})
    return 3;
  const auto reversed = parse(R"({"gap":0,"type":"row","children":[
      {"key":"y","type":"number"},{"type":"slider","key":"x"}],"key":"group"})");
  if (!reversed || *reversed == *pair || reversed->controls->children.front().key != "y") return 4;
  const auto switched = parse(R"({"key":"group","type":"column","gap":12,"children":[
      {"key":"x","type":"number"},{"key":"y","type":"slider"}]})");
  if (!switched || switched->controls != ControlsOverride{.key = "group", .column = true, .gap = 12,
      .children = {{"x", true}, {"y"}}}) return 5;
  if (!parse_live_config(R"({"schema":1,"scene":"sample","layout":{"x":{"width":128}}})", rules) ||
      !parse(row + R"(,"layout":{"x":{"width":120,"action":"fine"},"hint":{"visible":false}})") ||
      !parse(empty + R"(,"layout":{"hint":{"visible":true}})")) return 6;
  if (parse(row + R"(,"layout":{"y":{"width":120}})") ||
      parse(empty + R"(,"layout":{"x":{"action":"fine"}})") ||
      parse_live_config(R"({"schema":1,"scene":"sample","layout":{"y":{"action":"fine"}},"controls":)"
                        + row + "}", rules)) return 7;

  for (const auto* bad : {
      "null", "[]", "{}", R"({"key":"group","type":"row"})", R"({"type":"row","children":[]})",
      R"({"key":"group","children":[]})", R"({"key":"other","type":"row","children":[]})",
      R"({"key":"group","type":"stack","children":[]})", R"({"key":"group","type":"row","children":{}})",
      R"({"key":"group","type":"row","children":[],"action":"fine"})",
      R"({"key":"group","type":"row","children":[],"children":[]})",
      R"({"key":"group","type":"row","children":[],"gap":0,"\u0067ap":1})",
      R"({"key":"group","type":"row","children":[],"gap":"8"})",
      R"({"key":"group","type":"row","children":[],"gap":-1})",
      R"({"key":"group","type":"row","children":[],"gap":12.5})",
      R"({"key":"group","type":"row","children":[],"gap":1e999})"}) {
    if (parse(bad)) return 8;
  }
  auto list = [&](const std::string& items) {
    return parse(R"({"key":"group","type":"row","children":[)" + items + "]}");
  };
  for (const auto* bad : {
      "null", "[]", "{}", R"({"key":"x"})", R"({"type":"number"})", R"({"key":"z","type":"slider"})",
      R"({"key":"x","type":"row","children":[]})", R"({"key":"x","type":"slider","width":120})",
      R"({"key":"x","type":"number","key":"y"})", R"({"key":"x","type":"number"},)",
      R"({"key":"x","type":"slider"},{"key":"\u0078","type":"number"})",
      R"({"key":"x","type":"slider"},{"key":"y","type":"slider"})",
      R"({"key":"x","type":"number"},{"key":"y","type":"number"})",
      R"({"key":"x","type":"number"},{"key":"y","type":"slider"},{})"}) {
    if (list(bad)) return 9;
  }
  if (!list(R"({"key":"y","type":"slider"})") || !list(R"({"key":"x","type":"number"})")) return 10;
  rules.controls->keys = {"x", "x", "group", ""};
  if (list(R"({"key":"x","type":"slider"})") || list(R"({"key":"group","type":"slider"})") ||
      list(R"({"key":"","type":"slider"})")) return 11;
  rules.controls->maximum_gap = 6;
  if (parse(empty) || !parse(R"({"key":"group","type":"row","children":[],"gap":4.5})")) return 12;
  return 0;
}
