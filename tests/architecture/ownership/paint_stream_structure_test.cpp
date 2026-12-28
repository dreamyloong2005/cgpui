#include "scene_structure.hpp"

int main() try {
  using scene_guard::check;
  const std::string root = "tests/performance/paint_stream/";
  check("mcpp.toml", {"\"tests/performance/paint_stream\"", "\"tests/performance/paint_stream_windows\""});
  check(root + "mcpp.toml", {"sources=[\"rect_stream.cpp\",\"rect_writer.cpp\",\"rect_snapshot.cpp\",",
        "\"writer_state.cpp\",\"row_stream.cpp\",\"row_writer.cpp\"]",
        "cgpui.ui=", "cgpui.renderer=", "discover=[\"rect_stream_test.cpp\",\"rect_stream_storage_test.cpp\",",
        "\"rect_writer_test.cpp\",\"rect_writer_storage_test.cpp\",",
        "\"row_writer_test.cpp\",\"row_writer_storage_test.cpp\"]"},
        {"renderer-windows", "renderer-vulkan", "renderer-metal", "devtools"}, 30);
  check(root + "rect_stream.hpp", {"classRectStreamfinal", "std::vector<std::uint32_t>order_",
        "std::vector<cgpui::SolidRect>", "std::vector<cgpui::RoundedRectDraw>", "inline_bytes()const"},
        {"ui_paint_internal", "vector<cgpui::PaintCommand>", "std::span", "{return"}, 40);
  check(root + "rect_stream.cpp", {"RectStream::pack(", "RectStream::replay(", "image_invalidations()",
        "image_uploads()", "window_control_regions()", "max_inline_bytes", "PaintCommandKind::rounded_rect",
        "submit_paint_command_to_frame(", "std::bad_alloc", "frame.draw_rounded_rect(", "frame.draw_rect("},
        {"operatornew(", "std::sort", "stable_sort", "request_pixel_capture("}, 100);
  check(root + "rect_stream_test.cpp", {"submit_paint_command_to_frame(", "source.clear(", "->replay(",
        "RectWriter::record(", "matches(reference.draws[i],actual.draws[i])",
        "stroke_rounded_rect(", "truncated", "refused(", "draw_backdrop_blur(", "upload_image("},
        {"operatornew(", "steady_clock"}, 150);
  check(root + "rect_stream_storage_test.cpp", {"thread_local", "operatornew(", "fail_at", "submit_paint_command_to_frame(",
        "stream->replay(", "RECT_STREAM", "sizeof(PaintCommand)"}, {"steady_clock", "request_pixel_capture("}, 125);
  check(root + "rect_writer.hpp", {"classRectWriterfinal", "RectCounts", "std::optional<RectStream>record(",
        "std::bad_alloc", "std::length_error", "writer.valid_"}, {"RenderFrame", "PaintCommand", "PaintList"}, 70);
  check(root + "writer_state.hpp", {"classWriterState", "voidattach(", "remaining_"},
        {"PaintCommand", "PaintList", "ui_paint_internal"}, 45);
  check(root + "writer_state.cpp", {"WriterState::begin(", "remaining_", "valid_=false",
        "effective_nested_clip_rect(", "transform_clip_rect_to_framebuffer_aabb(", "compose_paint_metadata(",
        "clip_stack_record_for(", "composition_stack_record_for("},
        {"PaintCommand", "PaintList", "RectStream", "RowStream"}, 60);
  check(root + "rect_writer.cpp", {"RectStream::rounded_tag", "stream_.append(", "begin(", "attach(draw)"},
        {"PaintCommand", "PaintList", "submit_paint_command_to_frame(", "RectStream::pack(", "std::sort"}, 70);
  check(root + "rect_snapshot.hpp", {"read_rect_commands(", "constRectStream&"}, {"RenderFrame", "{return"}, 25);
  check(root + "rect_snapshot.cpp", {"stream.size()>max_inline_bytes/sizeof(PaintCommand)", "stream.replay(",
        "std::bad_alloc", "commands_.emplace_back(", "command.solid_rect.color="},
        {"stream.order_", "stream.solids_", "stream.rounded_"}, 80);
  check(root + "rect_writer_test.cpp", {"RectWriter::record(", "read_rect_commands(", "stream.reset()",
        "same_context(a.solid_rect,b.solid_rect)", "bytes-1", "cost-1"}, {"operatornew(", "steady_clock"}, 115);
  check(root + "rect_writer_storage_test.cpp", {"thread_local", "operatornew(", "fail_at", "RECT_WRITE",
        "RuntimePaintReservation::apply(", "failures(caught,", "failures(snapshot,"}, {"steady_clock"}, 125);
  check(root + "row_stream.hpp", {"enumclassKind:std::uint8_t", "std::vector<Kind>order_",
        "std::vector<cgpui::TextDraw>", "std::vector<cgpui::ImageDraw>", "std::vector<cgpui::SolidRect>"},
        {"PaintCommand", "PaintList", "string_view", "std::span", "{return"}, 38);
  check(root + "row_stream.cpp", {"RowStream::replay(", "frame.draw_text(", "frame.draw_image(",
        "frame.draw_rect(", "for(constautokind:order_)"},
        {"std::sort", "PaintCommand", "upload_image(", "layout_text_paint("}, 40);
  check(root + "row_writer.hpp", {"classRowWriterfinal:publicWriterState", "std::optional<RowStream>record(",
        "writer.valid_", "std::bad_alloc", "std::length_error"}, {"upload_image(", "RenderFrame"}, 65);
  check(root + "row_writer.cpp", {"bytes/cost", "begin(sizeof(Kind)", "attach(draw)",
        "detail::layout_text_paint(", "std::move(paint.glyphs)", "std::move(paint.lines)", "draw.asset=asset"},
        {"PaintList", "PaintCommand", "submit_paint_command_to_frame(", "std::sort"}, 85);
  check(root + "row_writer_test.cpp", {"submit_paint_command_to_frame(", "std::variant<SolidRect,TextDraw,ImageDraw>",
        "a.glyphs", "a.lines", "ImageSamplingMode::nearest", "clip_stack.truncated", "bytes-1",
        "stream->replay(actual)"}, {"operatornew(", "steady_clock"}, 165);
  check(root + "row_writer_storage_test.cpp", {"ROW_WRITE", "thread_local", "operatornew(", "fail_at",
        "RuntimePaintReservation::apply(", "submit_paint_command_to_frame(", "stream->replay(",
        "catch(conststd::bad_alloc&)", "measure_text("}, {"steady_clock", "request_pixel_capture("}, 150);
  const std::string windows = "tests/performance/paint_stream_windows/";
  check(windows + "mcpp.toml", {"[target.'cfg(os=\"windows\")'.dependencies]", "cgpui.tests-paint-stream=",
        "cgpui.tests-renderer=", "[target.'cfg(os=\"windows\")'.test]discover=[\"renderer_rect_stream_pixel_test.cpp\",",
        "\"renderer_row_stream_pixel_test.cpp\"]"},
        {"[dependencies]", "sources="}, 25);
  check(windows + "renderer_rect_stream_pixel_test.cpp", {"create_pixel_test_renderer(", "begin_pixel_capture(",
        "completed_pixel_capture(", "submit_paint_command_to_frame(", "RectWriter::record(", "RectStream::pack(",
        "read_rect_commands(", "work.batch_count", "submitted_draws", "rgba8==expected.pixels.rgba8",
        "pixel_near(", "RECT_STREAM_MATCH"}, {"create_dx12_renderer(", "create_vulkan_renderer(", "steady_clock"}, 145);
  check(windows + "renderer_row_stream_pixel_test.cpp", {"RowWriter::record(", "submit_paint_command_to_frame(",
        "fill_measured_text(", "draw_image(", "text_ink_shape(", "ink.shaped()", "upload_image(",
        "uploads.glyph_atlas_byte_count", "uploads.image_byte_count", "work.exact_match()", "actual.work==expected.work",
        "actual.pixels.rgba8==expected.pixels.rgba8", "ROW_STREAM_MATCH"},
        {"create_dx12_renderer(", "create_vulkan_renderer(", "steady_clock"}, 155);
  for (auto path : {"packages/ui/mcpp.toml", "packages/renderer/mcpp.toml", "tests/performance/mcpp.toml",
                    "tests/performance/static_theme/mcpp.toml", "tests/renderer/mcpp.toml", "examples/component_lab/mcpp.toml"})
    check(path, {"[package]"}, {"paint_stream", "paint-stream", "rect_stream", "rect_writer", "rect_snapshot",
          "row_stream", "row_writer", "writer_state"});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
