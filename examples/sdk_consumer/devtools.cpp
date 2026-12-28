// Decode CG1 requests locally. No pipe, preview host or action is involved.
#include "cgpui/devtools/preview_protocol.hpp"

#include <iostream>

int main() {
  using namespace cgpui::devtools;
  PreviewProtocol stream;
  const auto list = stream.decode("CG1 1 500 0 0 windows");
  if (!list.error.empty() || list.op != PreviewOp::windows || list.id != 1) return 1;

  // A window request requires a generation. Rejection still consumes its ID.
  const auto incomplete = stream.decode("CG1 2 500 17 0 tree");
  if (incomplete.op != PreviewOp::invalid || incomplete.error != "target") return 2;
  if (stream.decode("CG1 2 500 17 4 tree").error != "replay") return 3;

  const auto pick = stream.decode("CG1 3 250 17 4 pick 80 32");
  if (!pick.error.empty() || pick.op != PreviewOp::pick || pick.id != 3 ||
      pick.window != 17 || pick.generation != 4 || pick.timeout_ms != 250 ||
      pick.argument != "80 32") return 4;
  if (stream.decode("CG1 4 250 17 4 tree extra").error != "format") return 5;

  std::cout << "sdk_devtools_consumer: CG1 decoding, targeting and request ordering verified\n";
  return 0;
}
