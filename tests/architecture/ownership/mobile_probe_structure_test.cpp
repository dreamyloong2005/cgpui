#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const char* path) {
  std::ifstream input(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  if (!input) throw std::runtime_error(std::string("missing mobile probe file: ") + path);
  return {std::istreambuf_iterator<char>(input), {}};
}

void require(bool condition, const char* reason) {
  if (!condition) throw std::runtime_error(reason);
}
} // namespace

int main() {
  try {
    const auto workspace = read("mcpp.toml");
    require(workspace.contains("\"examples/mobile_demo\"") &&
                workspace.contains("[workspace.target.aarch64-linux-android]") &&
                workspace.contains("[workspace.target.x86_64-linux-android]"),
            "select the Android NDK by target, not by replacing the host toolchain");
    const auto member = read("examples/mobile_demo/mcpp.toml");
    require(member.contains("cgpui.core =") && member.contains("\"core_probe.cpp\"") &&
                member.contains("\"tests/mobile_core_probe_test.cpp\"") &&
                !member.contains("cgpui.platform") && !member.contains("cgpui.renderer") &&
                !member.contains("cgpui.ui") && !member.contains("cgpui.app"),
            "the toolchain probe must link core independently of desktop backends");
    const auto android = member.find("[target.'cfg(env = \"android\")'.build]");
    const auto jni = member.find("\"android/probe_jni.cpp\"");
    require(android < jni && jni < member.find("\n[", android) && !member.contains("os = \"linux\""),
            "only Android should compile the JNI bridge");
    const auto neutral = read("examples/mobile_demo/core_probe.h") +
                         read("examples/mobile_demo/core_probe.cpp");
    for (const auto* token : {"jni.h", "android/", "UIKit", "cgpui/platform/", "cgpui/ui/"}) {
      require(!neutral.contains(token), "keep the core probe independent of native hosts");
    }
    require(read("examples/mobile_demo/android/probe_jni.cpp").contains("cgpui_mobile_probe()") &&
                read("examples/mobile_demo/ios/main.m").contains("cgpui_mobile_probe()"),
            "both native hosts must run the same linked core probe");
    const auto gradle = read("examples/mobile_demo/android/build.gradle");
    require(gradle.contains("jniLibs") && !gradle.contains("externalNativeBuild") &&
                !gradle.contains("core_probe.cpp"),
            "Gradle packages the mcpp library; it must not rebuild C++");
    const auto xcode = read("examples/mobile_demo/ios/Probe.xcodeproj/project.pbxproj");
    const auto config = read("examples/mobile_demo/ios/Probe.xcconfig");
    require(xcode.contains("main.m") && xcode.contains("Probe.xcconfig") &&
                !xcode.contains("core_probe.cpp") && config.contains("$(PLATFORM_NAME)") &&
                workspace.contains("[workspace.target.aarch64-ios]") &&
                workspace.contains("[workspace.target.aarch64-ios-sim]") &&
                config.contains("libcgpui_mobile_probe.a") && config.contains("libcgpui_core.a"),
            "Xcode links SDK-specific mcpp archives without compiling core");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
