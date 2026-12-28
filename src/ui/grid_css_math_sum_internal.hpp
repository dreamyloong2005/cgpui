#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace cgpui::grid_css {

// Shared by the specified-value token walker and the computed-value
// expression serializer. Units still present at each stage may differ.
struct MathSum {
  struct Expression {
    std::string text;
    float coefficient;
    bool product = false;
  };
  std::map<std::string, float> terms;
  std::vector<Expression> functions;

  [[nodiscard]] bool simple() const;
  [[nodiscard]] bool number_only() const;
  void add(const MathSum& other, float scale);
  void scale(float factor, bool divide = false);
  void product(MathSum rhs, bool divide = false);
  [[nodiscard]] std::string text() const;
  [[nodiscard]] std::string factor() const;
  [[nodiscard]] std::string css() const;
};

} // namespace cgpui::grid_css
