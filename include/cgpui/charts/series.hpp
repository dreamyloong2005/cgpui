#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace cgpui::charts {

struct Sample {
  double x;
  double y;
  bool operator==(const Sample&) const = default;
};

enum class Sampling { extrema, full };

struct Vertex {
  std::size_t index; // Original index, not the position in the vertex array.
  Sample point;
  bool start = false; // True starts a run without a segment from the preceding vertex.
};

struct SeriesGeometry {
  std::vector<Vertex> vertices;
  std::size_t visible = 0; // Inclusive x range, including gaps, excluding clip neighbours.
  // Raw samples or block summaries consumed, plus outside neighbours tested.
  // Excludes binary search comparisons and reads of representatives for output.
  std::size_t inspected = 0;
};

// Append-only contract: every content change must advance version(). Growth
// preserves every earlier index and sample, so a viewport with a right clip
// neighbour may reuse its geometry. Replace the source to rewrite history.
class SeriesSource {
 public:
  virtual ~SeriesSource() = default;
  [[nodiscard]] virtual std::size_t size() const = 0;
  [[nodiscard]] virtual std::uint64_t version() const = 0;
  [[nodiscard]] virtual Sample at(std::size_t index) const = 0;
  // Includes missing values. Ties go to the earlier x; non-finite queries miss.
  [[nodiscard]] virtual std::optional<std::size_t> nearest(double x) const = 0;
  // Each finite run retains first, last, minimum and maximum per pixel in
  // source order, or all finite points in full mode. A segment crossing a
  // viewport edge can include its adjacent outside endpoint for clipping.
  [[nodiscard]] virtual SeriesGeometry geometry(
      double left, double right, std::size_t pixels, Sampling mode = Sampling::extrema) const = 0;
};

class Series final : public SeriesSource {
 public:
  Series();
  ~Series() override;
  Series(Series&&) noexcept;
  Series& operator=(Series&&) noexcept;

  // Finite, strictly increasing x across batches. Non-finite y breaks the
  // line. Rejection and empty batches do not change data or version.
  [[nodiscard]] bool append(std::span<const Sample> samples);
  [[nodiscard]] std::size_t size() const override;
  [[nodiscard]] std::uint64_t version() const override;
  [[nodiscard]] Sample at(std::size_t index) const override;
  [[nodiscard]] std::optional<std::size_t> nearest(double x) const override;
  [[nodiscard]] SeriesGeometry geometry(
      double left, double right, std::size_t pixels, Sampling mode = Sampling::extrema) const override;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::charts
