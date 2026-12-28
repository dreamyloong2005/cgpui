#include "row_stream.hpp"
#include "cgpui/renderer/renderer_frame.hpp"

namespace lab::paint_stream {
using namespace cgpui;

std::size_t RowStream::size() const { return order_.size(); }

std::size_t RowStream::inline_bytes() const {
  return size() * sizeof(Kind) + solids_.size() * sizeof(SolidRect) +
         texts_.size() * sizeof(TextDraw) + images_.size() * sizeof(ImageDraw);
}

void RowStream::replay(RenderFrame& frame) const {
  std::size_t solid = 0, text = 0, image = 0;
  for (const auto kind : order_) {
    switch (kind) {
      case Kind::solid: frame.draw_rect(solids_[solid++]); break;
      case Kind::text: frame.draw_text(texts_[text++]); break;
      case Kind::image: frame.draw_image(images_[image++]); break;
    }
  }
}

} // namespace lab::paint_stream
