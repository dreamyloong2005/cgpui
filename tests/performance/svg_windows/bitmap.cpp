#include "bitmap_source.hpp"

int main(int argc, char** argv) {
  return svg_windows::run(argc, argv, false, svg_windows::make_bitmap);
}
