#include "r3_structure.hpp"

namespace {
using namespace r3_structure;

void packages() {
  check("mcpp.toml", {"packages/raster", "packages/resources", "packages/maps", "packages/pdf\"",
                      "packages/pdfium", "examples/pdf", "examples/maps", "tests/resources",
                      "tests/maps", "tests/pdf", "packages/maps-archive", "examples/maps_scene", "tests/maps_archive"});
  for (const std::string name : {"core", "platform", "renderer", "ui", "app", "dock", "data_grid"})
    check("packages/" + name + "/mcpp.toml", {}, {"cgpui.maps", "cgpui.pdf", "cgpui.resources", "cgpui.raster"});
  check("include/cgpui/prelude.hpp", {}, {"cgpui/maps/", "cgpui/pdf/", "cgpui/resources/", "cgpui/raster/"});
  check("examples/component_lab/mcpp.toml", {}, {"cgpui.maps", "cgpui.pdf", "cgpui.resources", "cgpui.raster"});
  check("packages/raster/mcpp.toml", {"../../src/raster/*.cpp", "cgpui.renderer"},
        {"cgpui.ui", "cgpui.charts", "cgpui.resources", "cgpui.maps", "cgpui.pdf"});
  check("packages/charts/mcpp.toml", {"cgpui.raster"}, {"cgpui.pdf", "cgpui.maps"});
  check("packages/resources/mcpp.toml", {"../../src/resources/*.cpp", "cgpui.ui"},
        {"cgpui.pdf", "cgpui.maps", "cgpui.raster", "cgpui.charts"});
  check("packages/maps/mcpp.toml", {"../../src/maps/*.cpp", "!../../src/maps/archive*.cpp",
                                    "cgpui.raster", "cgpui.resources"},
        {"cgpui.pdf", "cgpui.charts", "cgpui.maps-archive"});
  check("packages/maps-archive/mcpp.toml", {"../../src/maps/archive*.cpp", "cgpui.maps ="},
        {"../../src/maps/*.cpp", "cgpui.example-", "cgpui.pdf"});
  check("packages/pdf/mcpp.toml", {"../../src/pdf/*.cpp", "!../../src/pdf/pdfium*.cpp", "cgpui.resources"},
        {"cgpui.pdfium", "cgpui.maps", "pdfium.lib", "-lpdfium"});
  check("packages/pdfium/mcpp.toml", {"../../src/pdf/pdfium*.cpp", "cgpui.pdf"},
        {"../../src/pdf/*.cpp", "pdfium.lib", "-lpdfium"});
  check("examples/pdf/mcpp.toml", {"cgpui.pdfium", "targets.lab_pdf]", "search.cpp", "search_input.cpp",
                                    "outline_fixture.cpp", "outline.cpp", "link_prompt.cpp", "link_prompt_paint.cpp",
                                    "thumbnails.cpp", "thumbnails_paint.cpp"},
        {"cgpui.markdown"});
  check("examples/maps_scene/mcpp.toml", {"cgpui.maps =", "targets.cgpui_maps_scene]", "scene.cpp", "offline.cpp"},
        {"cgpui.maps-archive", "cgpui.example-maps =", "cgpui.pdf", "runner.cpp"});
  check("examples/maps/mcpp.toml", {"cgpui.example-maps-scene", "cgpui.maps-archive", "targets.lab_maps]", "runner.cpp"},
        {"cgpui.pdf"});
  check("tests/resources/mcpp.toml", {"queue_test.cpp", "pool_test.cpp", "pool_owner_test.cpp", "pool_expiry_test.cpp",
                                       "pool_expiry_reentry_test.cpp", "upload_budget_test.cpp", "shutdown_test.cpp",
                                       "pool_retirement_test.cpp", "pool_replay_test.cpp"});
  check("tests/pdf/mcpp.toml", {"provider_test.cpp", "reader_test.cpp", "reader_suspend_test.cpp", "fixture_test.cpp",
                               "reader_retirement_test.cpp",
                               "flow_test.cpp", "reader_flow_test.cpp", "search_scan_test.cpp",
                               "reader_search_test.cpp", "search_panel_test.cpp", "search_highlight_test.cpp",
                               "pdfium_text_test.cpp", "targets.lab_pdf_probe]", "pdfium_layer_test.cpp",
                               "selection_range_test.cpp", "reader_selection_test.cpp", "selection_input_test.cpp",
                               "selection_keyboard_test.cpp", "selection_keyboard_tasks_test.cpp",
                               "selection_pdfium_keyboard_test.cpp",
                               "outline_fixture_test.cpp", "reader_outline_test.cpp", "outline_panel_test.cpp",
                               "pdfium_outline_test.cpp", "pdfium_outline_real_test.cpp",
                               "targets.lab_pdf_outline_probe]", "reader_link_test.cpp",
                               "link_policy_test.cpp", "link_prompt_test.cpp", "reader_thumbnails_test.cpp",
                               "thumbnail_panel_test.cpp", "targets.lab_pdf_thumbnail_probe]"});
  check("tests/core/mcpp.toml", {"utf8_test.cpp"});
  check("tests/maps/mcpp.toml", {"camera_test.cpp", "tiles_test.cpp", "overlay_test.cpp", "map_test.cpp",
                                 "targets.lab_maps_revisit]", "targets.lab_maps_pressure]", "pressure_run.cpp",
                                 "pressure_test.cpp", "../scene3d/process_sample.cpp",
                                 "map_owner_test.cpp", "map_expiry_test.cpp", "targets.lab_maps_probe]", "cgpui.example-maps-scene"},
        {"cgpui.maps-archive", "cgpui.example-maps =", "archive_test.cpp"});
  check("tests/maps_archive/mcpp.toml", {"cgpui.maps-archive", "archive_test.cpp", "targets.lab_maps_archive_probe]"});
}

void leaves() {
  const auto tests = read("tests/header_cleanliness/mcpp.toml");
  const auto ci = read("scripts/ci/architecture-header-targets.txt");
  for (const std::string name : {"raster/batch", "resources/queue", "resources/images", "renderer/image_cache_age", "maps/camera",
                                 "maps/tiles", "maps/archive", "maps/http", "maps/vector", "maps/overlay", "maps/map", "pdf/provider",
                                 "pdf/pdfium", "pdf/reader", "pdf/reader_status", "pdf/selection",
                                 "pdf/outline", "core/utf8", "ui/search_field"}) {
    const auto path = "cgpui/" + name + ".hpp";
    const auto leaf = read("include/" + path, 90);
    for (const auto* token : {"internal.hpp", "src/", " { return ", "windows.h", "dlfcn.h", "FPDF_"})
      if (leaf.contains(token)) throw std::runtime_error("implementation in " + path);
    auto test = name + "_header_cleanliness.cpp";
    std::ranges::replace(test, '/', '_');
    if (!tests.contains(test) || !ci.contains(test) ||
        !read("tests/header_cleanliness/" + test, 5).contains(path))
      throw std::runtime_error("missing standalone check for " + path);
  }
  check("include/cgpui/pdf/provider.hpp", {"PdfDocumentProvider", "text_layer(", "outline("},
        {"pdfium.hpp", "cgpui/ui/"});
  check("include/cgpui/pdf/selection.hpp", {"struct PdfTextLayer", "struct SelectionStatus"},
        {"provider.hpp", "cgpui/ui/"});
  check("include/cgpui/pdf/outline.hpp", {"struct PdfBookmark", "struct OutlineStatus"},
        {"provider.hpp", "cgpui/ui/"});
  check("include/cgpui/pdf/reader_status.hpp", {"SearchStatus", "SelectionStatus", "OutlineStatus", "LinkStatus",
                                               "ThumbnailStatus"},
        {"provider.hpp", "cgpui/ui/"});
  check("include/cgpui/pdf/reader.hpp", {"pdf/provider.hpp", "void suspend(", "void set_continuous(",
                                        "bool scroll_by(", "pdf/reader_status.hpp", "bool find(", "void clear_search(",
                                        "set_text_selection(", "selected_text(", "request_outline(", "bookmarks(",
                                        "inspect_link(", "pending_link(", "clear_link(", "set_thumbnails(",
                                        "thumbnail(", "thumbnail_residency("},
        {"pdfium.hpp", "FPDF_", "search_field.hpp"});
  check("include/cgpui/core/utf8.hpp", {"single_line("}, {"cgpui/"});
  check("src/core/utf8.cpp", {"utf8.hpp"}, {"cgpui/ui/", "cgpui/pdf/", "cgpui/markdown/"});
  read("include/cgpui/ui/detail/field_clipboard.hpp", 40);
  read("src/ui/workbench/field_clipboard.cpp", 90);
  check("src/ui/workbench/field_clipboard.cpp", {"field_clipboard_edit(", "edit_history_status()"},
        {"cgpui/dates/", "cgpui/data_grid/", "cgpui/markdown/", "examples/", "thread_local"});
  check("tests/ui/mcpp.toml", {"search_field_clipboard_test.cpp"});
  read("tests/support/search_clipboard_close.hpp", 55);
  for (auto path : {"tests/markdown/search_edges_test.cpp", "tests/pdf/search_panel_test.cpp"})
    check(path, {"close_during_paste("});
  check("src/ui/workbench/search_field_input.cpp", {"!clipboard_cancelled_"});
  for (auto path : {"src/ui/workbench/search_field_input.cpp", "src/dates/field_input.cpp",
                    "src/data_grid/editor_input.cpp"})
    check(path, {"detail::field_clipboard_edit("}, {"read_clipboard_text(", "write_clipboard_text("});
  for (const auto* path : {"src/ui/workbench/search_field.cpp", "src/ui/workbench/search_field_input.cpp"}) {
    read(path, 165);
    check(path, {"cgpui/ui/search_field.hpp"}, {"cgpui/markdown/", "cgpui/pdf/", "examples/"});
  }
  check("include/cgpui/resources/queue.hpp", {"class Queue"}, {"cgpui/", "ImageAsset"});
  check("include/cgpui/resources/images.hpp", {"resources/queue.hpp", "struct ImageResidency", "residency(", "cache_lifetime_ms"},
        {"cgpui/pdf/", "cgpui/maps/"});
  check("include/cgpui/maps/camera.hpp", {"MapCamera"}, {"cgpui/ui/", "cgpui/renderer/"});
  check("include/cgpui/maps/archive.hpp", {"maps/tiles.hpp", "ArchiveSource final : public TileSource"},
        {"cgpui/ui/", "fstream", "zip::"});
  check("include/cgpui/maps/tiles.hpp", {"TileSource", "DirectorySource"}, {"archive.hpp"});
  for (const std::string name : {"camera", "tiles", "archive", "overlay", "map"})
    check("include/cgpui/maps/" + name + ".hpp", {}, {"vector.hpp", "maps/http.hpp"});
  check("include/cgpui/maps/vector.hpp", {"maps/overlay.hpp", "maps/tiles.hpp", "struct VectorRule",
                                         "struct VectorStyle", "render_vector_tile(", "VectorSource final : public TileSource"},
        {"cgpui/ui/", "fstream", "plutovg", "mvt::", "archive.hpp"});
}

void sources() {
  // Walk the implementation directories as well as checking the required
  // leaves, so new files cannot silently escape the line or dependency rules.
  for (const std::string group : {"resources", "raster", "pdf", "maps", "maps_vector"}) {
    for (const auto& file : fs::directory_iterator(root / "src" / group)) {
      const auto name = file.path().filename().string();
      if (!name.ends_with(".cpp") && !name.ends_with(".hpp")) continue;
      const auto path = "src/" + group + "/" + name;
      const auto text = read(path, name.ends_with(".cpp") ? 165 : 90);
      const auto forbid = [&](std::initializer_list<const char*> tokens) {
        for (const auto* token : tokens)
          if (text.contains(token)) throw std::runtime_error(path + " depends on " + token);
      };
      forbid({"cgpui/prelude", "examples/", "cgpui/charts/"});
      if (group != "maps" && group != "maps_vector") forbid({"cgpui/maps/"});
      forbid({"cgpui/maps/http.hpp", "maps_http/", "winhttp.h", "curl/curl.h"});
      if (group != "maps_vector") forbid({"cgpui/maps/vector.hpp", "maps_vector/"});
      if (group == "maps_vector") {
        forbid({"cgpui/ui/", "cgpui/resources/", "cgpui/maps/archive.hpp", "ImagePool"});
        if (name != "paint.cpp") forbid({"plutovg"});
        if (name != "source.cpp") forbid({"fstream"});
        if (name != "style_internal.hpp" && name != "style.cpp" && name != "paint.cpp" && name != "source.cpp")
          forbid({"style_internal.hpp", "cgpui/maps/vector.hpp"});
      }
      if (group != "pdf") forbid({"cgpui/pdf/"});
      if (group == "pdf") forbid({"open_url(", "ShellExecute", "tree_view.hpp"});
      if (!name.starts_with("pdfium")) forbid({"pdfium.hpp", "pdfium_", "FPDF_", "dlfcn.h", "windows.h"});
      if (group == "raster" || name == "queue.cpp" || name.starts_with("camera"))
        forbid({"cgpui/ui/", "cgpui/resources/images", "images_internal.hpp"});
      if (group == "resources") forbid({"cgpui/raster/"});
    }
  }
  for (const std::string unit : {"raster/batch", "raster/batch_geometry", "resources/queue",
                                 "resources/images", "resources/images_cache", "resources/images_tasks",
                                 "pdf/reader", "pdf/pdfium_library", "pdf/pdfium_document",
                                 "pdf/pdfium_render", "pdf/pdfium_metadata", "maps/map", "maps/camera",
                                 "maps/tiles", "maps/tile_png", "maps/archive", "maps/archive_index",
                                 "maps/overlay", "maps/overlay_draw"})
    read("src/" + unit + ".cpp", 165);
  check("src/pdf/reader_internal.hpp", {"resources::ImagePool", "WindowRuntimeId owner"}, {"pdfium"});
  check("src/pdf/reader_open.cpp", {"cx.runtime.create_task_group()", "s->owner"}, {"cx.create_task_group()"});
  check("src/pdf/reader_pages.cpp", {"Reader::suspend(", "images.update(cx, {}, {})", "visible_slots(",
                                      "Priority::secondary", "thumbnail_raster("}, {"doc.render("});
  check("src/pdf/reader_raster_internal.hpp", {"struct Raster", "thumbnail_bit", "max_thumbnails"},
        {"reader.hpp", "cgpui/ui/"});
  check("src/pdf/reader_raster.cpp", {"Raster::reservation(", "Raster::draw(", "doc.render("});
  check("src/pdf/reader_thumbnails.cpp", {"Reader::thumbnail(", "images.find(", "images.residency("},
        {"provider->", "doc.render(", "images.flush(", "images.update("});
  check("src/pdf/reader_flow_internal.hpp", {"struct Flow", "struct PageSlot", "std::array<PageSlot, 3>"},
        {"reader.hpp", "cgpui/ui/", "cgpui/resources/", "cgpui/renderer/", "std::vector"});
  check("src/pdf/reader_flow.cpp", {"visible_slots(", "advance("},
        {"reader_internal.hpp", "cgpui/ui/", "cgpui/resources/", "cgpui/renderer/"});
  check("src/pdf/reader_flow_paint.cpp", {"paint_flow(", "list.draw_image("}, {"images.flush("});
  check("src/pdf/reader_search_scan_internal.hpp", {"struct SearchScan", "struct SearchHit"},
        {"reader.hpp", "cgpui/ui/", "cgpui/resources/"});
  check("src/pdf/reader_search_scan.cpp", {"scan_batch(", "doc.text(", "stop.stop_requested()"},
        {"reader_internal.hpp", "cgpui/ui/", "cgpui/resources/"});
  check("src/pdf/reader_search.cpp", {"scan_batch(", "doc->lane", "try_spawn_background_task(",
        "runtime_shutdown_token()", "std::stop_callback", "forget_completed_tasks()"}, {"search_field.hpp"});
  check("src/pdf/reader_pages.cpp", {"doc->lane"});
  check("src/pdf/provider.cpp", {"PdfDocumentProvider::text_bounds(", "PdfError::unsupported",
                                "PdfDocumentProvider::text_layer(", "PdfDocumentProvider::outline("});
  check("src/pdf/pdfium_text.cpp", {"Provider::text(", "Provider::text_bounds(", "FPDFText_GetRect("});
  check("src/pdf/reader_highlight.cpp", {"reveal_hit(", "paint_hit(", "list.fill_rect("},
        {"images.flush(", "provider->"});
  check("src/pdf/pdfium_layer.cpp", {"Provider::text_layer(", "FPDFText_GetCharBox(", "read_text("});
  check("src/pdf/reader_selection_range.cpp", {"select_range(", "utf8::valid("},
        {"reader_internal.hpp", "cgpui/ui/", "cgpui/resources/"});
  check("src/pdf/reader_selection_input.cpp", {"select_event(", "select_key(", "write_clipboard_text("}, {"provider->"});
  check("src/pdf/reader_selection_keyboard.cpp", {"TextSelection::step(", "select_key(", "finish_keys(", "selection_pages"},
        {"provider->", "text_layer(", "select_range(", "write_clipboard_text(", "try_spawn_background_task("});
  check("src/pdf/reader_selection_range_internal.hpp", {"struct BoxCursor", "struct BoxRange"},
        {"reader_internal.hpp", "cgpui/ui/", "KeyboardKey"});
  check("src/pdf/reader_selection_tasks.cpp", {"doc.lane", "text_layer(", "select_range(", "finish_keys("},
        {"KeyboardKey", "write_clipboard_text("});
  check("src/pdf/pdfium_outline.cpp", {"Provider::outline(", "FPDFBookmark_GetFirstChild(",
        "FPDFDest_GetDestPageIndex("}, {"FPDFAction_GetURIPath(", "open_url("});
  check("src/pdf/reader_hit.cpp", {"PaintedPages::hit("}, {"cgpui/ui/", "provider.hpp", "reader_internal.hpp"});
  check("src/pdf/reader_outline.cpp", {"metadata_task(", "doc.outline(", "utf8::single_line("});
  check("src/pdf/reader_link.cpp", {"metadata_task(", "doc.links(", "allowed_https_link(", "papers.hit("});
  check("src/pdf/reader_link_policy.cpp", {"allowed_https_link("}, {"reader_internal.hpp", "cgpui/ui/"});
  check("src/pdf/reader_metadata_internal.hpp", {"doc->lane", "metadata_busy", "view.generation"});
  for (const auto* path : {"src/pdf/reader_selection_tasks.cpp", "src/pdf/reader_metadata_internal.hpp"})
    check(path, {"try_spawn_background_task(", "runtime_shutdown_token()", "std::stop_callback",
                 "forget_completed_tasks()", "token.stop_requested()"});
  check("examples/pdf/outline.cpp", {"TreeView(", "reader.bookmarks(", "reader.go_to("},
        {"src/pdf/", "open_url(", "provider->"});
  check("examples/pdf/link_prompt.cpp", {"reader.inspect_link(", "try_open_url(", "reader.pending_link("},
        {"src/pdf/", "provider->"});
  check("examples/pdf/link_prompt_paint.cpp", {"PDF link URL", "measure_text("}, {"try_open_url("});
  check("examples/pdf/search.cpp", {"PDF find", "PDF search status", "field_.cancel()"}, {"src/pdf/"});
  check("examples/pdf/search_input.cpp", {"reader.find("}, {"src/pdf/"});
  check("examples/pdf/thumbnails.cpp", {"PDF thumbnails", "reader.set_thumbnails(", "reader.go_to("},
        {"src/pdf/", "provider->", "draw_image("});
  check("examples/pdf/thumbnails_paint.cpp", {"reader.thumbnail(", "list.draw_image("},
        {"src/pdf/", "provider->", "reader.go_to("});
  check("tests/pdf/native.cpp", {"flow_step(", "flow_probe.hpp", "search_probe.hpp", "search_step("});
  check("tests/pdf/flow_probe.hpp", {"ticket.frame()", "pixel_rgba8(", "s.images.visible"});
  check("tests/pdf/search_probe.hpp", {"ticket.frame()", "sample(", "result.scanned", "PDF search status",
        "changed_samples=", "control="});
  check("tests/pdf/native.cpp", {"selection_probe.hpp", "selection_step("});
  check("tests/pdf/selection_probe.hpp", {"pixel_rgba8(", "selected_text()", "dispatch_pointer_move("},
        {"write_clipboard"});
  check("tests/pdf/mcpp.toml", {"[targets.lab_pdf_clipboard_probe]", "clipboard_x11.cpp"});
  check("tests/pdf/clipboard_x11.cpp", {"private_display()", "!defined(__linux__)", "CGPUI_PDF_PRIVATE_DISPLAY", "peer->read_text()",
        "enable_text_clipboard(options)", "selected_text()", "dispatch_keystroke("},
        {"write_clipboard_text(", "try_open_url(", "MemoryClipboard"});
  check("scripts/dev/pdf_clipboard_x11.sh", {"Xvfb", "-displayfd", "-nolisten", "SO_PEERCRED",
        "CGPUI_PDF_PRIVATE_DISPLAY", "XAUTHORITY", "--private-x11"}, {"cgpui_start_test_display"});
  check("tests/pdf/outline_native.cpp", {"pixel_rgba8(", "write_outline_fixture(", "PDF outline"});
  check("tests/pdf/thumbnail_native.cpp", {"ticket.frame()", "pixel_rgba8(", "thumbnail_residency(",
        "write_outline_fixture(", "list.image_uploads()", "draws[0].asset.id", "idle_uploads=0"});
  check("tests/pdf/native.cpp", {"link_probe.hpp", "link_step("});
  check("tests/pdf/link_probe.hpp", {"pending_link(", "Open link", "press(27,"},
        {"try_open_url(", "press('O'"});
  check("src/maps/map_internal.hpp", {"resources::ImagePool", "WindowRuntimeId owner"});
  check("include/cgpui/maps/camera.hpp", {"struct TileId", "constexpr bool valid() const"});
  check("src/maps/tile_png.cpp", {"decode_tile_png(", "decode_image("}, {"fstream"});
  for (const auto* path : {"src/maps/tiles.cpp", "src/maps/archive.cpp"})
    check(path, {"detail::decode_tile_png(", "id.valid()"}, {"decode_image(", "cgpui/ui/"});
  check("src/maps/archive_index.cpp", {"ArchiveSource::Index::Index(", "zip::supported_extra(", "id.valid()"},
        {"decode_tile_png(", "ofstream"});
  check("src/maps/archive.cpp", {"ArchiveSource::load(", "local_header(", "stop.stop_requested()"},
        {"ofstream", "ImagePool"});
  check("examples/maps/main.cpp", {"--archive", "maps::ArchiveSource", "--attribution"});
  check("tests/maps/xyz_probe.hpp", {"ticket.frame()", "home_uploads=0"});
  read("tests/maps/pressure_run.cpp", 160);
  check("tests/maps/pressure_run.cpp", {"print_process_sample(", "task_group_count", "task_pool_completed_work_count",
        "provider.expired()", "s.resident", "map.last_tile_draws()"}, {"create_renderer(", "src/"});
  read("tests/maps/revisit.cpp", 160);
  check("tests/maps/revisit.cpp", {"128", "pixel_rgba8(", "ticket.frame()", "submitted_draws.image_count",
        "idle_uploads=0", "map.revisit"}, {"request_upload("});
  check("tests/maps_archive/archive_native.cpp", {"xyz_probe.hpp", "pixel_rgba8(", "map.archive"});
  check("src/maps/map_input.cpp", {"Map::State::bind_owner", "old.release_pointer"});
  check("src/maps/map_selection.cpp", {"state->owner != owner", "state->feature_epoch != epoch"});
  check("src/resources/images_owner.cpp", {"cx.runtime.create_task_group()", "cx.current_window().runtime_id()",
        "cx.runtime.defer(", "target.active()", "target.request_render()"}, {"cx.create_task_group()", "cx.defer("});
  check("src/resources/images_internal.hpp", {"Queue", "TaskGroup"});
  check("src/resources/priority_internal.hpp", {"service_order", "Priority::secondary", "on_screen("},
        {"images.hpp", "cgpui/ui/", "cgpui/renderer/"});
  check("src/resources/queue.cpp", {"detail::service_order"});
  check("src/resources/images_cache.cpp", {"ImagePool::reserve_uploads", "ImagePool::flush", "finish_uploads(",
                                          "ImagePool::residency", "detail::on_screen(", "image_cache_replay_due(",
                                          "entry.paint_frame = s.layout_frame"});
  check("src/maps/map_paint.cpp", {"image_cache_replay_due(", "s.overlay_paint_frame = s.layout_frame"});
  check("include/cgpui/renderer/image_cache_age.hpp", {"constexpr bool image_cache_replay_due("},
        {"cgpui/ui/", "cgpui/maps/", "cgpui/resources/"});
  for (auto path : {"src/renderer/dx12/dx12_image_cache.cpp", "src/renderer/vulkan/vulkan_image_texture_cache.cpp"})
    check(path, {"image_cache_idle_frames"});
  for (auto path : {"src/resources/images.cpp", "src/pdf/reader.cpp"})
    check(path, {"group.retire()"}, {"task_group_store_", "tasks_mutex_"});
  check("src/resources/images.cpp", {"s.upload_wake", "s.arm_expiry(cx)", "s.cancel_expiry()"}, {"s.signal(cx)"});
  check("src/resources/images_expiry.cpp", {"cx.runtime.schedule_timer(", "weak_from_this()", "self->queue.reset()",
                                             "runtime_shutdown_token()", "cancel_timer("},
        {"cx.schedule_timer(", "schedule_repeating_timer(", "steady_clock", "evict("});
  check("src/resources/images_owner.cpp", {"finish_uploads(", "runtime_shutdown_token()", "pending->with_context("});
  check("src/maps/map.cpp", {"Map::reserve_uploads"});
  check("src/pdf/reader.cpp", {"Reader::reserve_uploads"});
  for (const auto* path : {"src/resources/images_tasks.cpp", "src/pdf/reader_open.cpp"})
    check(path, {"runtime_shutdown_token()", "std::stop_callback", "forget_completed_tasks()"});
  check("src/pdf/pdfium_library.cpp", {"LoadLibraryExW", "dlopen", "is_absolute"});
}
} // namespace

int main() try {
  packages();
  leaves();
  sources();
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
