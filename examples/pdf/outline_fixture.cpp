#include "outline_fixture.hpp"

#include <fstream>
#include <iomanip>
#include <locale>
#include <string>
#include <string_view>
#include <vector>

namespace lab::pdf {

bool write_outline_fixture(const std::filesystem::path& path) {
  std::ofstream out(path, std::ios::binary | std::ios::noreplace);
  if (!out) return false;
  out.imbue(std::locale::classic());
  out << "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
  std::vector<std::streamoff> offsets;
  const auto object = [&](std::string_view body) {
    offsets.push_back(out.tellp());
    out << offsets.size() << " 0 obj\n" << body << "\nendobj\n";
  };
  object("<< /Type /Catalog /Pages 2 0 R /Outlines 9 0 R /PageMode /UseOutlines >>");
  object("<< /Type /Pages /Count 3 /MediaBox [0 0 612 792] /Resources << >>"
         " /Kids [3 0 R 5 0 R 7 0 R] >>");
  for (const std::string color : {"0.10 0.44 0.88", "0.08 0.68 0.28", "0.88 0.18 0.22"}) {
    const auto contents = std::to_string(offsets.size() + 2);
    object("<< /Type /Page /Parent 2 0 R /Contents " + contents + " 0 R >>");
    const auto data = color + " rg 0 0 612 792 re f";
    object("<< /Length " + std::to_string(data.size()) + " >>\nstream\n" + data + "\nendstream");
  }

  // Objects 10..15 are in depth-first order. Positive counts include all
  // visible descendants, not just the immediate children.
  object("<< /Type /Outlines /First 10 0 R /Last 15 0 R /Count 6 >>");
  object("<< /Title (Blue Harbor) /Parent 9 0 R /Next 11 0 R /Dest [3 0 R /Fit] >>");
  object("<< /Title (Field Notes) /Parent 9 0 R /Prev 10 0 R /Next 15 0 R"
         " /First 12 0 R /Last 14 0 R /Count 3 >>");
  object("<< /Title (Green Trail) /Parent 11 0 R /Next 14 0 R"
         " /First 13 0 R /Last 13 0 R /Count 1 /A << /S /GoTo /D [5 0 R /Fit] >> >>");
  // UTF-16BE BOM, U+7EA2 U+5CF0, space, U+1F680 (surrogate pair).
  object("<< /Title <FEFF7EA25CF00020D83DDE80> /Parent 12 0 R /Dest [7 0 R /Fit] >>");
  object("<< /Title (Return to Harbor) /Parent 11 0 R /Prev 12 0 R"
         " /A << /S /GoTo /D [3 0 R /Fit] >> >>");
  object("<< /Title (External) /Parent 9 0 R /Prev 11 0 R"
         " /A << /S /URI /URI (https://example.invalid/outline) >> >>");

  const std::streamoff xref = out.tellp();
  out << "xref\n0 " << offsets.size() + 1 << "\n0000000000 65535 f \n";
  for (const auto offset : offsets)
    out << std::setfill('0') << std::setw(10) << offset << " 00000 n \n";
  out << "trailer\n<< /Size " << offsets.size() + 1 << " /Root 1 0 R >>\nstartxref\n"
      << xref << "\n%%EOF\n";
  out.close();
  return out.good();
}

} // namespace lab::pdf
