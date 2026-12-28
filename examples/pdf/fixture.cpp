#include "fixture.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace lab::pdf {
namespace {
using View = std::string_view;
using std::to_string;
constexpr View ink = "0.08 0.16 0.28", muted = "0.29 0.37 0.48", paper = "1 1 1";
constexpr View grid = "0.86 0.89 0.93", blue = "0.10 0.44 0.88", red = "0.88 0.18 0.22";

std::string hour(unsigned index) {
  return (index < 4 ? "0" : "") + to_string(index + 6) + ":00";
}

std::string content(unsigned page, unsigned pages) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  // Top-left design coordinates. Text literals below are controlled ASCII,
  // free of parentheses and backslashes; do not pass in external text.
  const auto text = [&](int x, int baseline, int size, View color, View value) {
    out << color << " rg BT /F1 " << size << " Tf " << x << ' ' << 792 - baseline
        << " Td (" << value << ") Tj ET\n";
  };
  const auto box = [&](int x, int top, int w, int h, View color) {
    out << color << " rg " << x << ' ' << 792 - top - h << ' ' << w << ' ' << h << " re f\n";
  };
  constexpr View palette[]{blue, "0.03 0.48 0.45", "0.38 0.28 0.78", "0.10 0.34 0.64"};
  const auto accent = page > 1 && page == pages ? red : palette[(page - 1) % 4];
  std::array<int, 12> kw{8, 18, 34, 49, 71, 91, 96, 86, 70, 52, 30, 12};
  int daily = 0, morning = 0;
  for (unsigned i = 0; i < kw.size(); ++i) {
    kw[i] = kw[i] * (75 + static_cast<int>((page * 17 + i * 13 + page * i * 3) % 26)) / 100;
    daily += kw[i];
    if (i < 6) morning += kw[i];
  }
  const auto peak = static_cast<unsigned>(std::ranges::max_element(kw) - kw.begin());

  box(50, 40, 512, 120, accent);
  text(76, 83, 10, paper, "SOLAR ATLAS    /    DAILY REPORT");
  text(74, 131, 31, paper, "CGPUI Page " + to_string(page));
  for (int i = 0; i < 12; ++i) {
    const int h = kw[i] * 2 / 3;
    box(423 + 10 * i, 130 - h, 5, h, paper);
  }
  const auto metric = [&](int x, View label, View value) {
    text(x, 199, 10, muted, label);
    text(x - 1, 232, 23, ink, value);
  };
  metric(51, "DAILY YIELD", to_string(daily) + " kWh");
  metric(234, "PEAK HOUR", hour(peak));
  metric(416, "PEAK OUTPUT", to_string(kw[peak]) + " kW");
  for (int x : {210, 391}) box(x, 192, 1, 42, grid);
  box(50, 261, 512, 1, grid);

  text(50, 298, 18, ink, "Hourly generation");
  text(456, 297, 10, muted, "Power in kilowatts");
  for (int step = 0; step <= 100; step += 25) {
    const auto y = 536 - 2 * step;
    box(83, y, 479, 1, grid);
    text(50, y + 3, 10, muted, to_string(step));
  }
  for (int i = 0; i < 12; ++i) {
    const int x = 90 + 40 * i, top = 536 - kw[i] * 2;
    box(x, top, 25, 536 - top, i == static_cast<int>(peak) ? accent : "0.70 0.82 0.96");
    text(x + (kw[i] < 10 ? 10 : 7), top - 7, 10, ink, to_string(kw[i]));
    text(x + 1, 555, 9, muted, hour(i));
  }

  box(50, 591, 512, 108, "0.95 0.97 0.99");
  box(50, 591, 3, 108, accent);
  text(68, 618, 13, ink, "Morning production accounted for " + to_string((100 * morning + daily / 2) / daily) +
                          "% of daily yield.");
  text(68, 643, 11, muted, "Synthetic data. Each bar shows average power over the following hour.");
  text(68, 680, 11, accent, "https://example.invalid/page/" + to_string(page));
  box(50, 720, 512, 1, grid);
  text(50, 745, 10, muted, "CGPUI    /    SOLAR ATLAS");
  text(508, 745, 10, muted, to_string(page) + "  /  " + to_string(pages));
  return out.str();
}
} // namespace

bool write_fixture(const std::filesystem::path& path, unsigned pages) {
  if (!pages || pages > 300) return false;
  std::ofstream out(path, std::ios::binary | std::ios::noreplace);
  if (!out) return false;
  out.imbue(std::locale::classic());
  out << "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
  std::vector<std::streamoff> offsets;
  const auto object = [&] {
    offsets.push_back(out.tellp());
    out << offsets.size() << " 0 obj\n";
  };
  object();
  out << "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n";
  object();
  out << "<< /Type /Pages /Count " << pages << " /MediaBox [0 0 612 792]"
      << " /Resources << /Font << /F1 3 0 R >> >> /Kids [";
  for (unsigned i = 0; i < pages; ++i) out << 4 + i * 3 << " 0 R ";
  out << "] >>\nendobj\n";
  object();
  out << "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>\nendobj\n";
  for (unsigned page = 1; page <= pages; ++page) {
    const auto id = 4 + 3 * (page - 1);
    object();
    out << "<< /Type /Page /Parent 2 0 R /Contents " << id + 1
        << " 0 R /Annots [" << id + 2 << " 0 R] >>\nendobj\n";
    object();
    const auto data = content(page, pages);
    out << "<< /Length " << data.size() << " >>\nstream\n" << data << "\nendstream\nendobj\n";
    object();
    out << "<< /Type /Annot /Subtype /Link /Rect [68 106 278 126] /Border [0 0 0]"
        << " /A << /S /URI /URI (https://example.invalid/page/" << page << ") >> >>\nendobj\n";
    if (!out) return false;
  }
  const std::streamoff xref = out.tellp();
  out << "xref\n0 " << offsets.size() + 1 << "\n0000000000 65535 f \n";
  // Classic cross-reference entries have a fixed width of 20 bytes.
  for (const auto offset : offsets) {
    out.width(10);
    out.fill('0');
    out << offset << " 00000 n \n";
  }
  out << "trailer\n<< /Size " << offsets.size() + 1 << " /Root 1 0 R >>\nstartxref\n"
      << xref << "\n%%EOF\n";
  out.close();
  return out.good();
}

} // namespace lab::pdf
