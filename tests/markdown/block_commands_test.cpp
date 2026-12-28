#include "cgpui/markdown/editor.hpp"

#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::markdown;
  Editor e;
  const auto& doc = e.document();
  const std::string tasks = "- [ ] 收件\r\n  34) [X] checked\n- [x](url)\n~~~\n- [ ] code\n~~~";
  CHECK(e.reset(tasks) && e.toggle_task() && doc.source().starts_with("- [x]"));
  CHECK(e.history_bytes() == 2); // One removed byte and one inserted byte.
  CHECK(e.undo() && doc.source() == tasks);
  CHECK(e.find("checked") && e.toggle_task() && doc.line(1) == "  34) [ ] checked");
  CHECK(e.undo() && doc.source() == tasks);
  CHECK(e.find("url") && !e.toggle_task());
  CHECK(e.find("code") && !e.toggle_task() && !e.insert_table_row());

  const std::string table = "| h\\|1 | h2 |\r\n| :--- | ---: |\r\n| 尾 | t |";
  CHECK(e.reset(table) && e.insert_table_row());
  CHECK(doc.line(2) == "|   |   |" && doc.line(3) == "| 尾 | t |");
  CHECK(e.head() == doc.line_start(2) + 2 && doc.blocks().size() == 1);
  CHECK(e.replace("一") && doc.line(2) == "| 一  |   |");
  CHECK(e.undo() && e.undo() && doc.source() == table && !e.head());
  CHECK(e.find("尾") && e.insert_table_row() && doc.source() == table + "\r\n|   |   |");
  CHECK(e.undo() && e.redo() && doc.line(3) == "|   |   |");
  return 0;
}
