#include "cgpui/devtools/preview_protocol.hpp"

#include <charconv>

namespace cgpui::devtools {
namespace {
std::string_view take(std::string_view& line) {
  const auto space = line.find(' ');
  const auto field = line.substr(0, space);
  line.remove_prefix(space == line.npos ? line.size() : space + 1);
  return field;
}

template <class Number>
bool number(std::string_view text, Number& value) {
  if (text.empty() || (text.size() > 1 && text[0] == '0')) return false;
  Number result{};
  const auto end = text.data() + text.size();
  const auto [next, ec] = std::from_chars(text.data(), end, result);
  if (ec != std::errc{} || next != end) return false;
  value = result;
  return true;
}

PreviewOp operation(std::string_view verb) {
  if (verb == "windows") return PreviewOp::windows;
  if (verb == "tree") return PreviewOp::tree;
  if (verb == "pick") return PreviewOp::pick;
  if (verb == "act") return PreviewOp::act;
  if (verb == "wait") return PreviewOp::wait;
  if (verb == "capture") return PreviewOp::capture;
  if (verb == "reload") return PreviewOp::reload;
  if (verb == "handoff") return PreviewOp::handoff;
  return PreviewOp::invalid;
}
} // namespace

PreviewRequest PreviewProtocol::decode(std::string_view line) {
  PreviewRequest request;
  auto fail = [&](std::string_view reason) {
    request.error = reason;
    request.op = PreviewOp::invalid;
    return request;
  };
  if (line.empty() || line.size() > 512) return fail("format");
  const bool trailing_space = line.back() == ' ';
  for (unsigned char ch : line) if (ch < 32 || ch > 126) return fail("format");
  const auto version = take(line);
  if (!number(take(line), request.id) || !request.id) return fail("format");
  const bool parsed = number(take(line), request.timeout_ms) && number(take(line), request.window) &&
                      number(take(line), request.generation);
  if (version != "CG1") return fail("version");
  if (request.id <= last_id_) return fail("replay");
  last_id_ = request.id;
  if (!parsed || !request.timeout_ms || request.timeout_ms > 10000) return fail("format");
  const auto op = operation(take(line));
  if (op == PreviewOp::invalid) return fail("operation");
  if (trailing_space && op != PreviewOp::reload) return fail("format");
  if (op == PreviewOp::windows ? request.window || request.generation : !request.window || !request.generation)
    return fail("target");
  const bool needs_arg = op == PreviewOp::pick || op == PreviewOp::wait ||
                         op == PreviewOp::act || op == PreviewOp::reload || op == PreviewOp::handoff;
  if (needs_arg == line.empty() || line.starts_with(' ')) return fail("format");
  request.argument = line;
  request.op = op;
  return request;
}
} // namespace cgpui::devtools
