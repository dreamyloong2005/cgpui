#include "dx12_texture_internal.hpp"
#include <cstring>
#include <utility>

namespace cgpui {
namespace {
Result<Dx12TextureHandle> create_texture(
    std::uint32_t width, std::uint32_t height, std::uint32_t stride, DXGI_FORMAT format,
    std::span<const std::uint8_t> pixels, std::vector<std::uint8_t>* owner) {
  const UINT channels = format == DXGI_FORMAT_R8_UNORM ? 1 :
      format == DXGI_FORMAT_R8G8B8A8_UNORM ? 4 : 0;
  const auto row_bytes = std::uint64_t(width) * channels;
  const auto required = height ? std::uint64_t(stride) * (height - 1) + row_bytes : 0;
  if (!channels || !width || !height || width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
      height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION || stride < row_bytes ||
      pixels.size() < required) {
    return std::unexpected(Error{.code = ErrorCode::invalid_argument,
        .message = "DX12 texture requires supported format, valid extent, stride and pixel bytes"});
  }
  auto texture = std::make_shared<Dx12Texture>();
  texture->width = width;
  texture->height = height;
  texture->stride = static_cast<UINT>(row_bytes);
  texture->format = format;
  // Retain only the tight payload. Borrowed atlas pages, padding, trailing
  // bytes and excess capacity must not enter the immutable snapshot as-is.
  if (owner && stride == row_bytes && pixels.size() == required && owner->capacity() == required) {
    texture->pixels = std::move(*owner);
    return Dx12TextureHandle{std::move(texture)};
  }
  texture->pixels.resize(static_cast<std::size_t>(row_bytes * height));
  for (UINT row = 0; row < height; ++row) {
    std::memcpy(texture->pixels.data() + row * row_bytes,
                pixels.data() + std::size_t(row) * stride, static_cast<std::size_t>(row_bytes));
  }
  return Dx12TextureHandle{std::move(texture)};
}
} // namespace

Result<Dx12TextureHandle> dx12_create_texture(
    Dx12State&, std::uint32_t width, std::uint32_t height, std::uint32_t stride,
    DXGI_FORMAT format, std::span<const std::uint8_t> pixels) {
  return create_texture(width, height, stride, format, pixels, nullptr);
}

Result<Dx12TextureHandle> dx12_create_texture(Dx12State&, DecodedImageBitmap&& bitmap) {
  const auto format = bitmap.format == ImageFormat::rgba8_unorm ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_UNKNOWN;
  return create_texture(bitmap.width, bitmap.height, bitmap.stride, format, bitmap.pixels, &bitmap.pixels);
}
} // namespace cgpui
