#include "view_internal.hpp"

#include <cmath>
#include <numbers>

namespace cgpui::scene3d {
namespace {

using Vec = std::array<double, 3>;
constexpr float near_clip = 0.05F, far_clip = 200.0F;
constexpr float focal = 1 + std::numbers::sqrt2_v<float>; // cot(45 degrees / 2)

struct Axes {
  Vec right, up, back;
};

Axes axes(Orbit camera) {
  const double x = std::sin(camera.yaw), z = std::cos(camera.yaw);
  const double s = std::sin(camera.pitch), c = std::cos(camera.pitch);
  return {{z, 0, -x}, {-x * s, c, -z * s}, {x * c, s, z * c}};
}

Vec subtract(Vec a, Vec b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

Vec cross(Vec a, Vec b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

double dot(Vec a, Vec b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

struct Ray {
  Vec eye, direction;
};

// The direction has a unit forward component, not unit length. Thus t
// measures camera-space depth and is comparable to the projection planes.
Ray cast(Orbit camera, float aspect, Rect bounds, Point point) {
  const auto basis = axes(camera);
  const double x = (2.0 * (point.x - bounds.origin.x) / bounds.size.width - 1) * aspect / focal;
  const double y = (1 - 2.0 * (point.y - bounds.origin.y) / bounds.size.height) / focal;
  Ray ray;
  for (int i = 0; i < 3; ++i) {
    ray.eye[i] = basis.back[i] * camera.distance;
    ray.direction[i] = basis.right[i] * x + basis.up[i] * y - basis.back[i];
  }
  return ray;
}

// Double-sided Moller-Trumbore intersection. Keep the first triangle for
// equal depths to agree with a strict LESS depth test with clear value 1.
bool nearer(const Ray& ray, Vec a, Vec b, Vec c, double& closest) {
  const auto ab = subtract(b, a), ac = subtract(c, a);
  const auto p = cross(ray.direction, ac);
  const double determinant = dot(ab, p);
  if (determinant == 0) return false;
  const auto from = subtract(ray.eye, a);
  const double u = dot(from, p) / determinant;
  if (u < 0 || u > 1) return false;
  const auto q = cross(from, ab);
  const double v = dot(ray.direction, q) / determinant;
  if (v < 0 || u + v > 1) return false;
  const double t = dot(ac, q) / determinant;
  if (t < near_clip || t >= closest) return false;
  closest = t;
  return true;
}

} // namespace

std::array<float, 16> detail::projection(Orbit camera, float aspect) {
  const auto basis = axes(camera);
  constexpr float depth = far_clip / (far_clip - near_clip);
  // Row-major. Clip w is the distance along the forward axis. The two
  // depth planes map to 0 and w; the backend owns the framebuffer Y flip.
  std::array<float, 16> matrix{};
  for (int i = 0; i < 3; ++i) {
    matrix[i] = static_cast<float>(basis.right[i] * focal / aspect);
    matrix[4 + i] = static_cast<float>(basis.up[i] * focal);
    matrix[8 + i] = static_cast<float>(-basis.back[i] * depth);
    matrix[12 + i] = static_cast<float>(-basis.back[i]);
  }
  matrix[11] = (camera.distance - near_clip) * depth;
  matrix[15] = camera.distance;
  return matrix;
}

std::optional<std::uint32_t> SceneView::pick(Point point) const {
  if (const auto index = state_->pick_index(point)) return state_->model->objects_[*index].id;
  return {};
}

std::optional<std::size_t> SceneView::State::pick_index(Point point) const {
  if (!pass || !contains(bounds, point)) return {};
  const auto ray = cast(camera, aspect, bounds, point);
  const auto vertex = [&](std::size_t index) -> Vec {
    const auto& v = pass->vertices[pass->indices[index]].position;
    return {v[0], v[1], v[2]};
  };
  std::optional<std::size_t> object;
  std::size_t i = 0;
  double closest = far_clip;
  for (std::size_t index = 0; index < model->objects_.size(); ++index) {
    const auto& run = model->objects_[index];
    for (; i < run.index_end; i += 3) {
      if (nearer(ray, vertex(i), vertex(i + 1), vertex(i + 2), closest)) object = index;
    }
  }
  return object;
}

} // namespace cgpui::scene3d
