#include "viewer.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <utility>

namespace lab::model {
namespace {
using namespace cgpui;

std::filesystem::path path_from_utf8(const std::string& value) {
  if (value.empty() || value.contains('\0')) return {};
  auto* first = reinterpret_cast<const char8_t*>(value.data());
  return std::filesystem::path(std::u8string_view(first, value.size()));
}

bool extension(const std::filesystem::path& path, std::string_view expected) {
  auto text = path.extension().u8string();
  for (auto& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return std::ranges::equal(text, expected);
}

Source dropped(const DragDropPayload& payload) {
  if (payload.files.size() == 1) {
    auto file = path_from_utf8(payload.files[0]);
    if (extension(file, ".glb")) return {std::move(file), {}};
  } else if (payload.files.size() == 2) {
    auto file = path_from_utf8(payload.files[0]), buffer = path_from_utf8(payload.files[1]);
    if (extension(buffer, ".gltf")) std::swap(file, buffer);
    if (extension(file, ".gltf") && extension(buffer, ".bin")) return {std::move(file), std::move(buffer)};
  }
  return {};
}
} // namespace

Viewer::Viewer(Source source) : pending_(std::move(source)) {}
bool Viewer::loading() const { return loading_; }
bool Viewer::failed() const { return failed_; }

void Viewer::open(Source source, const WindowRuntimeContext& cx) {
  pending_ = source;
  failed_ = false;
  loading_ = true;
  status_ = "Loading model...   Esc to cancel";
  jobs_.replace(cx, [source = std::move(source)](std::stop_token stop) -> LoadResult {
    auto input = read_model(source.file, source.buffer, stop);
    if (!input) return std::unexpected(input.error());
    return prepare_preview(std::move(*input), stop);
  });
}

void Viewer::receive() {
  auto ready = jobs_.take();
  if (!ready) return;
  loading_ = false;
  failed_ = !*ready || !install(std::move(**ready));
  status_ = failed_ ? "Cannot load model. Drop GLB or glTF + BIN, or press R to retry." : "";
}

bool Viewer::switch_event(const PlatformEvent& event, const WindowRuntimeContext& cx) {
  if (const auto* drop = std::get_if<DragDropped>(&event);
      drop && drop->payload.kind == DragDropPayloadKind::files && drop->action == DragDropAction::copy) {
    Source source;
    try { source = dropped(drop->payload); } catch (const std::filesystem::filesystem_error&) {}
    if (!source.file.empty()) open(std::move(source), cx);
    else {
      jobs_.cancel();
      loading_ = false;
      failed_ = true;
      status_ = "Drop one GLB or a glTF file together with its BIN.";
      cx.request_render();
    }
    return true;
  }
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (!key || key->action != KeyAction::pressed || key->repeated || key->modifiers.alt ||
      key->modifiers.super || key->modifiers.control) return false;
  if (key->key_code == 'R' && !pending_.file.empty()) {
    open(pending_, cx);
    return true;
  }
  if (key->key_code != 27 || !loading_) return false;
  jobs_.cancel();
  loading_ = false;
  status_ = "Load cancelled. Press R to retry.";
  cx.request_render();
  return true;
}

} // namespace lab::model
