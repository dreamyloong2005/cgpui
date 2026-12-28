#pragma once

#include "cgpui/ui/grid_css.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace cgpui::grid_css {

enum class Kind { ident, function, string, dimension, number, percent, symbol };

struct Token {
  Kind kind;
  std::size_t offset;
  std::string text;
  float value = 0;
  bool integer = false;
};

struct Failure {
  std::size_t offset;
  std::string message;
};

[[nodiscard]] bool equal(std::string_view a, std::string_view b);
[[nodiscard]] std::vector<Token> tokenize(std::string_view source, std::size_t* last_end = nullptr);
[[nodiscard]] bool custom_ident(const Token& token);

class Cursor {
 public:
  Cursor(std::span<const Token> tokens, std::size_t end, GridCssContext ctx = {});
  GridCssContext context;
  bool important = false;
  std::size_t order = 0;
  std::string_view wide;
  [[nodiscard]] std::span<const Token> remaining() const;
  [[nodiscard]] bool empty() const;
  [[nodiscard]] bool at(Kind kind) const;
  [[nodiscard]] bool is(std::string_view keyword) const;
  [[nodiscard]] bool has_strings() const;
  [[nodiscard]] const Token& peek() const;
  const Token& next();
  bool take(std::string_view keyword);
  bool accept(char symbol);
  void expect(char symbol);
  void finish() const;
  [[noreturn]] void fail(std::string message) const;
  [[nodiscard]] int integer();
  [[nodiscard]] std::string name();

 private:
  std::span<const Token> tokens_;
  std::size_t end_;
};

using Track = GridTrack;
using Tracks = std::vector<Track>;

[[nodiscard]] int math_integer(Cursor& in);
[[nodiscard]] float math_number(Cursor& in);
[[nodiscard]] std::optional<GridAspectRatio> ratio(Cursor& in);
[[nodiscard]] Track length(Cursor& in);
[[nodiscard]] Track track_size(Cursor& in);
void names(Cursor& in, std::vector<std::string>& line);
[[nodiscard]] bool intrinsic_repeat(const std::vector<GridRepeat>& groups);
void suppress_intrinsic_repeat(Tracks& tracks, GridLineNames& names, std::vector<GridRepeat>& groups);
void track_list(Cursor& in, GridTemplate& grid, bool columns, bool explicit_only = false);
void implicit_list(Cursor& in, Tracks& tracks);
void template_value(Cursor& in, GridTemplate& grid, bool shorthand);
// The outer display and inline-size cascade independently. The public
// enum combines them only for the auto-size case after parsing.
struct Container {
  GridTemplate grid;
  bool inline_display = false;
  std::optional<bool> lanes_display;
};

void container_property(std::string_view name, Cursor& in, Container& container);
void resolve_display(Container& container, GridCssContext context);
void container_size(std::string_view name, Cursor& in, GridTemplate& grid);
void containment(std::string_view name, Cursor& in, GridContainment& value);
struct Values;
void lane_property(std::string_view name, Cursor& in, GridTemplate& grid, Values* values);

struct Line {
  int number = 0;
  std::string name;
  bool span = false;
  std::span<const Token> expression;
};

// Keep all four specified lines until every declaration has been
// applied. Resolving opposing spans earlier would lose later overrides.
struct Item {
  Line row_start, column_start, row_end, column_end;
  GridPlacement placement;
};

void item_property(std::string_view name, Cursor& in, Item& item);
GridBreak fragmentation(Cursor& in, bool inside);
void item_display_property(std::string_view name, Cursor& in, std::string& display);
void validate_item_flow(std::string_view name, Cursor& in);
[[nodiscard]] std::optional<GridEdgeLength> edge_length(Cursor& in, bool allow_signed);
void item_edges(std::string_view name, Cursor& in, GridPlacement& item);
bool item_minimum(Cursor& in, GridPlacement& item, bool width);
void item_limit(std::string_view name, Cursor& in, GridPlacement& item);
[[nodiscard]] GridPlacement resolve(Item item);
void alignment(std::string_view name, Cursor& in, GridPlacement& item);
void alignment(std::string_view name, Cursor& in, GridTemplate& grid);
void distribution(std::string_view name, Cursor& in, GridTemplate& grid);

} // namespace cgpui::grid_css
