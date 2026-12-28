#include "text_dwrite_collection_fixture.hpp"
#include "cgpui/renderer/text/text_glyphs.hpp"
#include "cgpui/renderer/text/text_paragraph_layout.hpp"
#include "text/text_dwrite_collection_win32_internal.hpp"

#include <dwrite_3.h>

#include <filesystem>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace cgpui_test {
namespace {
using namespace cgpui;

// Include only the requested face. No installation or process-wide registration.
ComPtr<IDWriteFontCollection1> single_face(const std::filesystem::path& path) {
  ComPtr<IDWriteFactory3> factory;
  ComPtr<IDWriteFontFaceReference> reference;
  ComPtr<IDWriteFontSetBuilder> builder;
  ComPtr<IDWriteFontSet> fonts;
  ComPtr<IDWriteFontCollection1> collection;
  if (!dwrite_factory() || FAILED(dwrite_factory()->QueryInterface(IID_PPV_ARGS(&factory))) ||
      FAILED(factory->CreateFontFaceReference(path.c_str(), nullptr, 0,
          DWRITE_FONT_SIMULATIONS_NONE, &reference)) ||
      FAILED(factory->CreateFontSetBuilder(&builder)) ||
      FAILED(builder->AddFontFaceReference(reference.Get())) ||
      FAILED(builder->CreateFontSet(&fonts)) ||
      FAILED(factory->CreateFontCollectionFromFontSet(fonts.Get(), &collection))) return {};
  return collection;
}

std::string source(const FontDescriptor& font) {
  auto run = shape_text("A", font);
  if (run.used_backend != TextShapingBackend::directwrite ||
      !run.missing_glyphs.empty() || run.glyph_count() != 1) return {};
  return text_glyph_paint_metadata(run).front().key.font_face_path;
}
} // namespace

bool verify_dwrite_collection_scope() {
  set_default_text_shaping_backend(TextShapingBackend::native);
  const FontDescriptor normal{.family = "Segoe UI"};
  const FontDescriptor bold{.family = normal.family, .weight = font_weight_bold};
  const FontDescriptor other{.family = "Arial"};
  const auto regular = source(normal), heavy = source(bold), unrelated = source(other);
  CHECK(!regular.empty() && !heavy.empty() && regular != heavy && !unrelated.empty());
  const auto first = single_face(dwrite_wide(regular));
  const auto second = single_face(dwrite_wide(heavy));
  CHECK(first && second);
  TextMeasurementCache cache;
  TextParagraphLayoutCache paragraphs;
  CHECK(!cache.measure("A", bold).cache_hit);
  CHECK(!paragraphs.layout("A", bold).cache_hit);
  {
    // Same family and shape-cache keys, but only one weight is available.
    ScopedDWriteFontCollection outer(*first.Get());
    CHECK(source(bold) == regular && source(other) == unrelated);
    const auto local = cache.measure("A", bold);
    CHECK(!local.cache_hit && !cache.measure("B", bold).cache_hit && cache.entry_count() == 1);
    CHECK(text_glyph_paint_metadata(local.measurement.shape_run).at(0).key.font_face_path == regular);
    CHECK(!paragraphs.layout("A", bold).cache_hit && !paragraphs.layout("B", bold).cache_hit);
    CHECK(paragraphs.entry_count() == 1);
    std::string parallel;
    std::thread([&] { parallel = source(bold); }).join();
    CHECK(parallel == heavy);
    {
      ScopedDWriteFontCollection inner(*second.Get());
      CHECK(source(normal) == heavy && source(bold) == heavy);
    }
    CHECK(source(bold) == regular);
  }
  CHECK(source(bold) == heavy && source(normal) == regular);
  CHECK(cache.measure("A", bold).cache_hit && !cache.measure("B", bold).cache_hit);
  CHECK(paragraphs.layout("A", bold).cache_hit && !paragraphs.layout("B", bold).cache_hit);
  return true;
}

bool probe_syriac_supplement(const char* path, const CursiveProbe& probe) {
  std::error_code error;
  const auto file = std::filesystem::canonical(path, error);
  CHECK(!error && std::filesystem::is_regular_file(file, error));
  const auto collection = single_face(file);
  CHECK(collection && collection->GetFontFamilyCount() == 1);
  ComPtr<IDWriteFontFamily1> family;
  ComPtr<IDWriteFont> font;
  BOOL covered = FALSE;
  CHECK(SUCCEEDED(collection->GetFontFamily(0, &family)) &&
        SUCCEEDED(family->GetFont(0, &font)) &&
        SUCCEEDED(font->HasCharacter(0x0860, &covered)) && covered);
  const auto face = dwrite_face_for_font(font.Get(), 32);
  CHECK(face && !face->info.face.font.family.empty() &&
        std::filesystem::equivalent(file, dwrite_wide(face->info.face.path), error));
  const CursiveSample sample{"U+0860", "\u0860", face->info.face.font.family.c_str()};
  ScopedDWriteFontCollection local(*collection.Get());
  for (float scale : {1.F, 1.5F, 2.F})
    CHECK(probe(sample, DpiScale{scale}, true, face->info.face.path));
  return true;
}
} // namespace cgpui_test
