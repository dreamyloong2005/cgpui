#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& name) {
  auto root = std::filesystem::path(__FILE__);
  if (root.is_relative()) root = std::filesystem::absolute(root);
  root = root.parent_path().parent_path().parent_path();
  std::ifstream file(root / name);
  if (!file) throw std::runtime_error("missing planning owner: " + name);
  return {std::istreambuf_iterator<char>(file), {}};
}
void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}
bool has(const std::string& source, const char* token) {
  return source.find(token) != std::string::npos;
}
}

int main() {
  try {
    for (const char* name : {"image_vertex", "image_geometry", "image_color",
                             "text_vertex", "text_geometry", "text_positioning"}) {
      const auto source = read(std::string("include/cgpui/renderer/planning/") + name + ".hpp");
      require(std::count(source.begin(), source.end(), '\n') <= 40 &&
                  !has(source, "vulkan") && !has(source, "windows.h") &&
                  !has(source, "src/") && !has(source, "for ("),
              "public planning leaves must remain small and renderer-neutral");
    }
    for (const char* name : {"image_geometry", "image_color", "text_geometry", "text_positioning", "glyph_foreground"}) {
      const auto source = read(std::string("src/renderer/planning/") + name + ".cpp");
      require(std::count(source.begin(), source.end(), '\n') <= 150 &&
                  !has(source, "vulkan") && !has(source, "Vulkan") &&
                  !has(source, "dx12") && !has(source, "cgpui/ui/"),
              "CPU image/text algorithms belong only to neutral implementation modules");
    }
    const auto ink = read("src/renderer/planning/glyph_foreground_internal.hpp");
    require(has(ink, "class GlyphForeground") && !has(ink, "for (") &&
                std::count(ink.begin(), ink.end(), '\n') < 40, "glyph foreground is a private planning leaf");
    for (const auto* file : {"src/renderer/planning/glyph_geometry.cpp", "src/renderer/metal/metal_text.mm"}) {
      const auto draw = read(file);
      require(has(draw, "foreground.at(glyph.key.byte_offset)") && !has(draw, "rich_text_runs"),
              "use original cluster offsets for shared foreground resolution");
    }
    const auto atlas = read("src/renderer/vulkan/vulkan_glyph_atlas_draw_data.cpp");
    const auto lookup = read("src/renderer/planning/glyph_lookup_internal.hpp");
    const auto geometry = read("src/renderer/planning/glyph_geometry.cpp");
    const auto metal = read("src/renderer/metal/metal_text.mm");
    require(has(lookup, "enum class GlyphLookupHistory") && has(lookup, "find_cached_glyph(") &&
                !has(lookup, "push_back(") && std::count(lookup.begin(), lookup.end(), '\n') < 28 &&
                has(geometry, "GlyphLookupHistory::record") && has(geometry, "find_cached_glyph(") &&
                has(atlas, "GlyphLookupHistory::skip") &&
                has(read("src/renderer/dx12/dx12_text_draws.cpp"), "GlyphLookupHistory::skip") &&
                has(metal, "find_cached_glyph(") && !has(metal, "glyph_cache.lookup("),
            "only diagnostic planning may accumulate glyph lookup history");
    require(has(atlas, "vulkan_resolve_composed_opacity(") && has(atlas, "quad.color.a *= opacity") &&
                !has(atlas, "text_draw.color"), "composition must preserve individual glyph colors");
    const auto image = read("src/renderer/vulkan/vulkan_image_vertex_buffer.cpp");
    const auto text = read("src/renderer/vulkan/vulkan_text_vertex_buffer.cpp");
    const auto tint = read("src/renderer/vulkan/vulkan_image_color.cpp");
    const auto positioning = read("src/renderer/vulkan/vulkan_text_positioning.cpp");
    require(has(image, "return build_image_vertices(") && !has(image, "image_uv_bounds(") &&
                !has(image, "append_image_quad_vertices("),
            "Vulkan image buffer must forward CPU geometry rather than duplicate it");
    require(has(text, "return build_text_vertices(") && !has(text, "append_text_quad_vertices("),
            "Vulkan text buffer must forward CPU geometry rather than duplicate it");
    require(has(tint, "return resolve_image_tint(") && !has(tint, "value_or("),
            "Vulkan tint must forward to its neutral owner");
    require(has(positioning, "return position_text_bounds(") && !has(positioning, "std::round"),
            "Vulkan text positioning must forward to its neutral owner");
    require(has(read("src/renderer/vulkan/vulkan_image_pipeline_internal.hpp"),
                "using VulkanImageVertex = ImageVertex;") &&
                has(read("src/renderer/vulkan/vulkan_text_pipeline_internal.hpp"),
                    "using VulkanTextVertex = TextVertex;"),
            "Vulkan pipeline vertex types must be compatible aliases");
    const auto manifest = read("tests/renderer-neutral/mcpp.toml");
    require(!has(manifest, "renderer-vulkan") && !has(manifest, "renderer-dx12"),
            "neutral geometry tests cannot link a native renderer");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
