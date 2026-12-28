#include "../core_probe.h"

#include <iostream>

int main() {
  // Starting a second host in the same process must not depend on prior state.
  for (int run = 0; run < 2; ++run) {
    if (const int status = cgpui_mobile_probe(); status != 0) {
      std::cerr << "mobile core probe failed: " << status << '\n';
      return status;
    }
  }
  return 0;
}
