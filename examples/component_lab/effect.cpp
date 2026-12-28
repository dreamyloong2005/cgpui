#include "effect_file.hpp"
#include "progress.hpp"
#include "window.hpp"

#include <iostream>

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "Usage: lab_effect <progress.cgeffect>\n";
    return 2;
  }
  auto program = lab::load_effect(argv[1]);
  if (!program) {
    std::cerr << program.error().message << '\n';
    return 3;
  }
  lab::Progress scene;
  scene.set_effect(*program);
  return lab::run(scene, "CGPUI - Slang Progress");
}
