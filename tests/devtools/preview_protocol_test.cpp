#include "cgpui/devtools/preview_protocol.hpp"

int main() {
  using namespace cgpui::devtools;
  PreviewProtocol stream;
  if (stream.decode("CG2 1 100 0 0 windows").error != "version") return 1;
  auto first = stream.decode("CG1 1 100 0 0 windows");
  if (first.id != 1 || first.op != PreviewOp::windows || !first.error.empty()) return 2;
  if (stream.decode("CG1 1 500 1 1 act demo/slider right").error != "replay") return 3;
  auto query = stream.decode("CG1 2 10000 42 7 pick 11 22");
  if (query.op != PreviewOp::pick || query.id != 2 || query.window != 42 || query.generation != 7 ||
      query.timeout_ms != 10000 || query.argument != "11 22") return 4;
  if (stream.decode("CG1 4 100 42 7 eval x").error != "operation" ||
      stream.decode("CG1 3 100 42 7 tree").error != "replay") return 5;
  for (auto input : {"", "CG1 0 1 0 0 windows", "CG1 01 1 0 0 windows", "CG1 1 -1 0 0 windows",
                     "CG1 1 0 0 0 windows", "CG1 1 10001 0 0 windows", "CG1 1 4294967297 0 0 windows",
                     "CG1 18446744073709551616 1 0 0 windows", "CG1 1 1 6 7 windows", "CG1 1 1 0 0 tree",
                     "CG1 1 1 1 0 act x", "CG1 1 1 0 1 capture", "CG1 1 1 1 1 capture x", "CG1 1 1 1 1 tree ",
                     "CG1 1 1 1 1 pick", "CG1 1 1 1 1 wait", "CG1 1 1 1 1 reload", "CG1 1 1 1 1 act",
                     "CG1 1 1 1 1 act  x", "CG1 1 1 1 1 reload x\n", "CG1 1 1 1 1 tree\r"}) {
    auto invalid = PreviewProtocol{}.decode(input);
    if (invalid.op != PreviewOp::invalid || invalid.error.empty()) return 6;
  }
  std::string large = "CG1 5 1 1 7 reload ";
  large.resize(512, 'x');
  if (stream.decode(large).op != PreviewOp::reload || stream.decode(large + 'x').error != "format") return 7;
  large[53] = 0;
  if (PreviewProtocol{}.decode(large).error != "format") return 8;
  const auto spaced = stream.decode("CG1 6 100 42 7 tree ");
  if (spaced.error != "format" || spaced.id != 6 || spaced.window != 42 || spaced.generation != 7 ||
      stream.decode("CG1 6 100 42 7 tree").error != "replay") return 9;
  if (stream.decode("CG1 7 100 42 7 reload {} ").op != PreviewOp::reload) return 10;
  if (stream.decode("CG1 8 100 42 7 handoff hold").op != PreviewOp::handoff ||
      stream.decode("CG1 9 100 0 0 handoff resume").error != "target" ||
      stream.decode("CG1 10 100 42 7 handoff").error != "format") return 11;
  return 0;
}
