#include "r3_structure.hpp"

namespace {
using namespace r3_structure;

void feature_selection() {
  check("tests/maps/mcpp.toml", {"map_keyboard_test.cpp"});
  check("include/cgpui/maps/map.hpp", {"selected() const;"}, {"step_selection(", "feature_epoch"});
  check("src/maps/map_internal.hpp", {"step_selection(bool reverse);", "feature_epoch"});
  check("src/maps/map_input.cpp", {"s.step_selection(", "ImeComposition", "cx.input.pointer_captured"},
        {"Map::append_elements(", "WidgetNode{"});
  check("src/maps/map_selection.cpp", {"Map::State::step_selection(", "layer.visible()", "Map::append_elements(",
                                      "AccessibilityActionKind::invoke", "item.id == s.selection"},
        {"PaintList", "plan_tiles(", "raster::", "pool.", "cgpui/maps/archive.hpp"});
  check("src/maps/map_paint.cpp", {"list.stroke_rounded_rect(", "State::caption("}, {"step_selection("});
  check("tests/maps/map_keyboard_test.cpp", {"TestApp", "dispatch_keystroke(", "accessibility_snapshot("},
        {"src/maps/", "request_upload("});
}

void vector_maps() {
  check("mcpp.toml", {"packages/maps-vector", "examples/maps_vector", "tests/maps_vector"});
  check("packages/maps-vector/mcpp.toml", {"targets.cgpui_maps_vector]", "cgpui.maps =", "cgpui.core =",
                                          "../../src/maps_vector/*.cpp"},
        {"cgpui.maps-archive", "cgpui.example-", "../../src/maps/*.cpp", "vendor.plutovg ="});
  // The ordered renderer dependency supplies public PlutoVG headers and its static define.
  check("packages/maps/mcpp.toml", {"cgpui.ui ="});
  check("packages/ui/mcpp.toml", {"cgpui.renderer ="});
  check("packages/renderer/mcpp.toml", {"vendor.lunasvg ="});
  check("third_party/lunasvg/mcpp.toml", {"vendor.plutovg ="});
  check("third_party/plutovg/mcpp.toml", {"PLUTOVG_BUILD_STATIC", "include_dirs"});
  for (const std::string path : {"packages/maps", "packages/maps-archive", "examples/maps", "examples/maps_scene",
                                 "examples/studio", "tests/maps", "tests/maps_archive"})
    check(path + "/mcpp.toml", {}, {"maps-vector", "maps_vector"});
  check("examples/maps_vector/mcpp.toml", {"cgpui.example-maps-scene", "cgpui.maps-vector", "survey.cpp",
                                          "targets.lab_maps_vector]", "runner.cpp"},
        {"cgpui.maps-archive", "cgpui.example-maps ="});
  check("examples/maps_vector/main.cpp", {"maps::VectorSource", "--night", "--attribution", "lab::maps::survey("});
  check("examples/maps_vector/survey.hpp", {"cgpui/maps/vector.hpp"});
  check("examples/maps_vector/survey.cpp", {"VectorStyle survey(", "shore", "routes"});
  check("examples/maps_scene/runner.cpp", {"CGPUI_EXIT_AFTER_FIRST_FRAME", "visible_ready("},
        {"ArchiveSource", "VectorSource", "DirectorySource"});
  check("tests/maps_vector/mcpp.toml", {"cgpui.maps-vector", "cgpui.example-maps-vector", "vector_tile_test.cpp",
                                       "vector_source_test.cpp", "vector_invalid_test.cpp",
                                       "targets.lab_maps_vector_probe]", "native.cpp"});
  check("tests/maps_vector/native.cpp", {"xyz_probe.hpp", "map.vector", "pixel_rgba8("});
  for (const auto* path : {"examples/maps_vector", "tests/maps_vector"})
    for (const auto& file : fs::directory_iterator(root / path))
      if (file.path().extension() == ".cpp" || file.path().extension() == ".hpp")
        check(file.path().lexically_relative(root).generic_string(), {}, {"src/maps_vector/", "plutovg"});

  check("src/maps_vector/tile_internal.hpp", {"struct Tag", "struct Item", "decode(Bytes"});
  check("src/maps_vector/wire_internal.hpp", {"struct Field", "next_field("});
  check("src/maps_vector/decode_internal.hpp", {"struct Layer", "struct Tile", "decode_geometry("});
  check("src/maps_vector/style_internal.hpp", {"maps/vector.hpp", "valid_style(", "paint("});
  check("src/maps_vector/wire.cpp", {"next_field(", "utf8::valid(", "Field::append("});
  check("src/maps_vector/tile.cpp", {"decode(Bytes", "decode_layer("});
  check("src/maps_vector/layer.cpp", {"decode_value(", "decode_feature("});
  check("src/maps_vector/feature.cpp", {"decode_tags(", "decode_geometry("});
  check("src/maps_vector/geometry.cpp", {"decode_geometry(", "check_stop("});
  check("src/maps_vector/style.cpp", {"render_vector_tile(", "mvt::decode(", "mvt::plan(", "mvt::paint("});
  check("src/maps_vector/source.cpp", {"VectorSource::load(", "id.valid()", "render_vector_tile(", "stop.stop_requested()"});
  check("src/maps_vector/paint.cpp", {"plutovg_canvas_fill(", "plutovg_canvas_stroke(",
                                     "PLUTOVG_FILL_RULE_NON_ZERO", "plutovg_convert_argb_to_rgba("});
}

void http_maps() {
  check("mcpp.toml", {"packages/maps-http", "tests/maps_http"});
  for (const std::string path : {"packages/maps", "packages/maps-vector", "packages/maps-archive",
                                 "packages/app", "packages/ui", "packages/core", "packages/resources",
                                 "examples/maps_scene", "examples/maps_vector", "examples/maps", "examples/studio",
                                 "tests/maps", "tests/maps_vector", "tests/maps_archive"})
    check(path + "/mcpp.toml", {}, {"maps-http", "maps_http", "winhttp.lib", "-lcurl"});
  check("packages/maps-http/mcpp.toml", {"cgpui.maps =", "maps_http/source.cpp", "maps_http/endpoint.cpp",
                                         "maps_http/headers.cpp", "maps_http/curl.cpp", "maps_http/win32.cpp",
                                         "winhttp.lib", "-lcurl"},
        {"maps-archive", "maps-vector", "src/maps/"});
  check("include/cgpui/maps/tiles.hpp", {"struct TilePolicy", "virtual TilePolicy policy()"},
        {"HttpSource", "HttpGrant", "VectorSource"});
  check("include/cgpui/maps/http.hpp", {"TileAccess::denied", "bool prefetch = false", "struct HttpGrant",
                                         "class HttpSource final : public TileSource"},
        {"winhttp", "curl/", "http_internal", "maps/vector.hpp", "maps/archive.hpp"});
  check("src/maps/map.cpp", {"constrain(limits, policy)", "policy.prefetch"});
  check("tests/maps_http/mcpp.toml", {"cgpui.maps-http", "http_headers_test.cpp", "http_grant_test.cpp",
                                      "targets.lab_maps_http_probe]", "loopback.cpp"});
  check("tests/maps_http/loopback.cpp", {"TileAccess::loopback_test", "source.load("}, {"TileAccess::https"});
  check("scripts/dev/map_http_fixture.py", {"127.0.0.1", "HTTPServer", "CASES", "requests", "probe"});
  check("src/maps_http/source.cpp", {"parse_endpoint(", "http::get(", "id.valid()", "http::cacheable(",
                                      "detail::decode_tile_png(", "stop.stop_requested()"});
  check("src/maps_http/endpoint.cpp", {"parse_endpoint(", "https://", "http://127.0.0.1:"});
  check("src/maps_http/headers.cpp", {"cacheable(", "max-age=", "content-length", "image/png"});
  check("src/maps_http/win32.cpp", {"WinHttpSendRequest(", "WINHTTP_DISABLE_REDIRECTS",
                                    "WINHTTP_DISABLE_AUTHENTICATION", "WINHTTP_ACCESS_TYPE_NO_PROXY"},
        {"SECURITY_FLAG_IGNORE", "WinHttpSetCredentials("});
  check("src/maps_http/curl.cpp", {"curl_easy_perform(", "CURLOPT_FOLLOWLOCATION, 0L",
                                   "CURLOPT_SSL_VERIFYPEER, 1L", "CURLOPT_SSL_VERIFYHOST, 2L"});
  for (const auto& file : fs::directory_iterator(root / "src/maps_http")) {
    const auto name = file.path().filename().string();
    if (!name.ends_with(".cpp") && !name.ends_with(".hpp")) continue;
    const auto path = "src/maps_http/" + name;
    read(path, name.ends_with(".cpp") ? 165 : 90);
    check(path, {}, {"cgpui/ui/", "cgpui/resources/", "examples/", "fstream", "ImagePool", "maps_vector/"});
    if (name != "win32.cpp") check(path, {}, {"windows.h", "WinHttp", "winhttp.h"});
    if (name != "curl.cpp") check(path, {}, {"curl/", "curl_easy_"});
  }
}
} // namespace

int main() try {
  feature_selection();
  vector_maps();
  http_maps();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
