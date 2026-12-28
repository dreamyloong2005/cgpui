#pragma once

#include "cgpui/media/avi.hpp"

#include <fstream>
#include <string>

namespace avi_fixture {
using Bytes = std::string;
namespace fs = std::filesystem;

inline void put(Bytes& b, std::size_t at, std::uint32_t value, unsigned bytes = 4) {
  for (unsigned i = 0; i < bytes; ++i) b.at(at + i) = static_cast<char>(value >> (8 * i));
}

inline Bytes chunk(Bytes id, const Bytes& data) {
  id.resize(8);
  put(id, 4, static_cast<std::uint32_t>(data.size()));
  return id + data + Bytes(data.size() % 2, 0);
}

inline Bytes track(const char* name, unsigned scale, unsigned rate, unsigned length,
                   const Bytes& format, unsigned start = 0) {
  Bytes h(56, 0);
  h.replace(0, 4, name);
  put(h, 20, scale);
  put(h, 24, rate);
  put(h, 28, start);
  put(h, 32, length);
  if (h.compare(0, 4, "auds") == 0) h.replace(44, 2, format, 12, 2); // nBlockAlign
  return chunk("LIST", "strl" + chunk("strh", h) + chunk("strf", format));
}

inline Bytes mono_pcm(unsigned rate) {
  Bytes pcm(16, 0);
  put(pcm, 0, 1, 2);
  put(pcm, 2, 1, 2);
  put(pcm, 4, rate);
  put(pcm, 8, 2 * rate);
  put(pcm, 12, 2, 2);
  put(pcm, 14, 16, 2);
  return pcm;
}

inline Bytes extended_pcm(unsigned rate, unsigned channels, std::uint32_t mask) {
  auto pcm = mono_pcm(rate);
  pcm.resize(40, 0);
  put(pcm, 0, 0xfffe, 2);
  put(pcm, 2, channels, 2);
  put(pcm, 8, 2 * rate * channels);
  put(pcm, 12, 2 * channels, 2);
  put(pcm, 16, 22, 2);
  put(pcm, 18, 16, 2);
  put(pcm, 20, mask);
  // KSDATAFORMAT_SUBTYPE_PCM, GUID fields in RIFF byte order.
  pcm.replace(24, 16, "\x01\0\0\0\0\0\x10\0\x80\0\0\xaa\0\x38\x9b\x71", 16);
  return pcm;
}

struct Temporary {
  fs::path dir, path;
  ~Temporary() {
    std::error_code ec;
    fs::remove(path, ec);
    fs::remove(dir, ec);
  }
  bool write(const Bytes& bytes) const {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return bool(out);
  }
  cgpui::media::Result<std::unique_ptr<cgpui::media::Decoder>> read(const Bytes& bytes) const {
    if (!write(bytes)) return std::unexpected(cgpui::media::Error::io);
    return cgpui::media::open_avi(path);
  }
};
} // namespace avi_fixture
