// No direct still-image reference: only the renderer can pull in stb's
// GIF decoder from a later archive on a single-pass linker.
#include "cgpui/renderer/gif_decode.hpp"
#include "image_samples.hpp"

int main() {
  const auto result = cgpui::decode_gif(image_samples::animated_gif(3));
  if (!result.ready() || result.gif.frames.size() != 2 ||
      result.gif.loop.infinite || result.gif.loop.repeat_count != 3) {
    return 1;
  }
  const auto& second = result.gif.frames[1];
  return second.duration_ms == 100 && second.bitmap.pixels.size() == 4 &&
                 second.bitmap.pixels[3] == 255
             ? 0
             : 2;
}
