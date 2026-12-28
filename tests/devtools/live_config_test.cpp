#include "cgpui/devtools/live_config.hpp"

#include <string>

int main() {
  using namespace cgpui;
  using namespace cgpui::devtools;
  const LiveSchema rules{"progress", {"surface"}, {{"gap", 0, 24}}, {"fill"}};
  auto parse = [&](std::string_view value) { return parse_live_config(value, rules); };
  const auto patch = parse(R"({
    "scene":"progress", "schema":1, "parameters":{"fill":"#ff0000"},
    "theme":{"colors":{"surface":"#0A2bFD"},"spacing":{"gap":1.25e1}}
  })");
  if (!patch || patch->colors.at("surface") != LiveRgb{10, 43, 253} ||
      patch->parameters.at("fill") != LiveRgb{255, 0, 0} || patch->spacing.at("gap") != 12.5f)
    return 1;
  Theme original;
  original.set_spacing(theme_token("gap"), 4).set_color(theme_token("other"), {1, 0, 0, 1});
  auto changed = live_theme(original, *patch);
  if (changed.spacing(theme_token("gap")) != 12.5f || !changed.color(theme_token("other")) ||
      original.spacing(theme_token("gap")) != 4 || original.color(theme_token("surface")) ||
      changed.color(theme_token("fill"))) return 2;
  if (parse("\xEF\xBB\xBF" R"({"schema":1,"scene":"pr\u006fgress"})") != LivePatch{}) return 3;
  for (const auto* bad : {
      R"({})", R"({"schema":2,"scene":"progress"})", R"({"schema":1,"scene":"other"})",
      R"({"schema":1,"scene":"progress",})", R"({"schema":1,"scene":"progress"}garbage)",
      R"({"schema":1,"scene":"progress","sc\u0065ne":"progress"})",
      R"({"schema":1,"scene":"progress","fraction":0.8})",
      R"({"schema":1,"scene":"progress","effects":{"source":"other.slang"}})",
      R"({"schema":1,"scene":"progress","parameters":{"fill":"#000"}})",
      R"({"schema":1,"scene":"progress","parameters":{"fill":"#00xx00"}})",
      R"({"schema":1,"scene":"progress","parameters":{"surface":"#FFFFFF"}})",
      R"({"schema":1,"scene":"progress","theme":{"spacing":{"bad":0}}})",
      R"({"schema":1,"scene":"progress","theme":{"colors":{"surface":1}}})",
      R"({"schema":1,"scene":"progress","theme":{"colors":{"surface":"#abcdef","surface":"#FFFFFF"}}})",
      R"({"schema":1,"scene":"progress","theme":{"unknown":{}}})",
      R"({"schema":1,"scene":"progress","theme":[{}]})"}) {
    if (parse(bad)) return 4;
  }
  for (const auto* n : {"NaN","Infinity","-1","25","1e300","1e-900","01","1.",".1","+2","1 e3","- 3","1e+"}) {
    if (parse(std::string(R"({"schema":1,"scene":"progress","theme":{"spacing":{"gap":)") +
              n + "}}}")) return 5;
  }
  const auto broken = parse("{\n \"schema\":1,\n \"scene\":}");
  if (broken || broken.error().line != 3 || broken.error().column != 10) return 6;
  if (parse(std::string(live_config_byte_limit + 1, ' '))) return 7;
  return 0;
}
