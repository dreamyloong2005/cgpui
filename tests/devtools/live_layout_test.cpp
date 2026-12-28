#include "cgpui/devtools/live_config.hpp"

#include <string>

int main() {
  using namespace cgpui::devtools;
  LiveSchema rules{.scene = "sample", .color_parameters = {"fill"}, .layout = {
      {.key = "demo/slider", .width = WidthRange{96, 200}, .actions = {"adjust", "fine-adjust"}},
      {.key = "demo/hint", .visibility = true}}};
  auto parse = [&](const std::string& layout) {
    return parse_live_config(R"({"schema":1,"scene":"sample","layout":)" + layout + "}", rules);
  };
  const auto edited = parse(R"({"demo/slider":{"width":128.5,"action":"fine-adjust"},
                                "demo/hint":{"visible":false}})");
  if (!edited || edited->layout.size() != 2 ||
      edited->layout.at("demo/slider") != LayoutOverride{.width = 128.5f, .action = "fine-adjust"} ||
      edited->layout.at("demo/hint") != LayoutOverride{.visible = false}) return 1;
  const auto same = parse(R"({"demo/hint":{"visible":false},
                              "demo\/slider":{"action":"fine-adjust","width":1.285e2}})");
  if (!same || *same != *edited || parse("{}") != LivePatch{} ||
      parse_live_config(R"({"scene":"sample","schema":1})", rules) != LivePatch{}) return 2;
  const auto all = parse_live_config(R"({"layout":{"demo/hint":{"visible":true},
      "demo/slider":{"width":96}}, "schema":1,"scene":"sample","parameters":{"fill":"#ff0000"}})", rules);
  if (!all || all->parameters.at("fill") != LiveRgb{255, 0, 0} ||
      all->layout.at("demo/hint").visible != true ||
      all->layout.at("demo/slider") != LayoutOverride{.width = 96.f} ||
      !parse(R"({"demo/slider":{"width":200}})") || !parse(R"({"demo/slider":{"action":"adjust"}})")) return 3;

  for (const auto* bad : {
      "null", "[]", R"({"unknown":{"visible":true}})", R"({"demo/slider":{}})",
      R"({"demo/slider":{"width":120},"demo\/slider":{"width":140}})",
      R"({"demo/slider":{"width":120,"\u0077idth":120}})",
      R"({"demo/slider":{"width":120,"width":140}})",
      R"({"demo/slider":{"width":120,"visible":true}})",
      R"({"demo/hint":{"width":120}})", R"({"demo/hint":{"action":"adjust"}})",
      R"({"demo/hint":{"visible":1}})", R"({"demo/hint":{"visible":"false"}})",
      R"({"demo/hint":{"visible":t rue}})", R"({"demo/hint":{"visible":falsex}})",
      R"({"demo/slider":{"type":"slider"}})", R"({"demo/slider":{"fraction":0.5}})",
      R"({"demo/slider":{"width":"120"}})", R"({"demo/slider":{"width":95.99}})",
      R"({"demo/slider":{"width":200.1}})", R"({"demo/slider":{"width":1e999}})",
      R"({"demo/slider":{"action":null}})", R"({"demo/slider":{"action":"Adjust"}})",
      R"({"demo/slider":{"action":"adjust "}})", R"({"demo/slider":{"action":"unknown"}})",
      R"({"demo/slider":{"action":""}})"}) {
    if (parse(bad)) return 4;
  }
  const auto bad = parse_live_config(R"({"schema":1,"scene":"sample","parameters":{"fill":"#ff0000"},
      "layout":{"demo/hint":{"visible":false},
                "demo/slider":{"action":"bad"}}})", rules);
  if (bad || bad.error().line != 3 || !bad.error().column || bad.error().message.empty()) return 5;
  if (parse_live_config(R"({"schema":1,"scene":"sample","layout":{},"layout":{}})", rules)) return 6;
  rules.layout[0].actions.push_back("");
  if (parse(R"({"demo/slider":{"action":""}})")) return 7;
  rules.layout.push_back({.key = "demo/slider", .visibility = true});
  if (parse(R"({"demo/slider":{"width":120}})")) return 8;
  rules.layout.clear();
  if (parse("{}") || parse(R"({"demo/hint":{"visible":true}})")) return 9;
  return 0;
}
