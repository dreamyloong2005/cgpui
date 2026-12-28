#pragma once

#include "../../examples/scene3d/scene.hpp"
#include "probe_image.hpp"

#include <iostream>

namespace lab::scene3d::probe {

using Samples = std::array<Pixel, 8>;

inline bool matches(Pixel p, unsigned id) {
  if (!p[3]) return false;
  return id == 1 ? p[2] > p[0] + 45 && p[1] > p[0] + 20 :
         id == 2 && p[0] > p[2] + 45 && p[0] > p[1] + 25;
}

class Readback : public ProbeImage {
 public:
  using ProbeImage::ProbeImage;

  // Both objects span both sides of the middle band. Neither submission
  // order alone can yield the required blue-left / orange-right pattern.
  bool depth(const Scene& scene, Samples& reference, bool save = false) const {
    std::size_t i = 0;
    for (float x : {-.11F, .11F}) {
      for (float y : {0.F, .04F, -.16F, .16F}) {
        const auto point = offset(scene.model.bounds(), x, y);
        const auto id = x > 0 && std::abs(y) < .1F ? 2u : 1u;
        const auto p = at(point);
        if (!matches(p, id) || scene.model.pick(point) != id || (!save && !close(reference[i], p))) {
          std::cerr << "sample " << i << " expected object " << id << " rgb="
                    << +p[0] << ',' << +p[1] << ',' << +p[2] << '\n';
          return false;
        }
        if (save) reference[i] = p;
        ++i;
      }
    }
    return true;
  }

  bool tilted(const Scene& scene) const {
    // The downward-shifted panel distinguishes a vertically flipped
    // offscreen attachment from the same view in native UI coordinates.
    const auto box = scene.model.bounds();
    const auto top = offset(box, .11F, -.1F), bottom = offset(box, .11F, .1F);
    return scene.model.pick(top) == 1 && scene.model.pick(bottom) == 2 &&
           matches(at(top), 1) && matches(at(bottom), 2);
  }
};

} // namespace lab::scene3d::probe
