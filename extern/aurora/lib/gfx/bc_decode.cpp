#include "bc_decode.hpp"

#include <algorithm>
#include <cstring>

#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../../extern/bcdec/bcdec.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace aurora::gfx {
DecodedBc decode_bc(BcFormat format, uint32_t width, uint32_t height, uint32_t mips, std::span<const uint8_t> source,
                    uint32_t maxDimension) {
  if (width == 0 || height == 0 || width > 16384 || height > 16384 || mips == 0 || mips > 15) {
    return {};
  }
  const size_t blockSize = format == BcFormat::Bc1 ? 8 : 16;
  uint32_t first = 0;
  while (first + 1 < mips && std::max(width >> first, height >> first) > maxDimension) {
    ++first;
  }

  size_t sourceSize = 0;
  size_t outputSize = 0;
  for (uint32_t mip = 0; mip < mips; ++mip) {
    const size_t w = std::max(width >> mip, 1u);
    const size_t h = std::max(height >> mip, 1u);
    sourceSize += ((w + 3) / 4) * ((h + 3) / 4) * blockSize;
    if (mip >= first) {
      outputSize += w * h * 4;
    }
  }
  if (source.size() < sourceSize) {
    return {};
  }

  DecodedBc result{std::max(width >> first, 1u), std::max(height >> first, 1u), mips - first, {}};
  result.data.resize(outputSize);
  const uint8_t* input = source.data();
  uint8_t* output = result.data.data();
  for (uint32_t mip = 0; mip < mips; ++mip) {
    const uint32_t w = std::max(width >> mip, 1u);
    const uint32_t h = std::max(height >> mip, 1u);
    if (mip < first) {
      input += static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * blockSize;
      continue;
    }
    for (uint32_t y = 0; y < h; y += 4) {
      for (uint32_t x = 0; x < w; x += 4) {
        uint8_t block[64];
        switch (format) {
        case BcFormat::Bc1:
          bcdec_bc1(input, block, 16);
          break;
        case BcFormat::Bc3:
          bcdec_bc3(input, block, 16);
          break;
        case BcFormat::Bc7:
          bcdec_bc7(input, block, 16);
          break;
        }
        input += blockSize;
        const uint32_t columns = std::min(w - x, 4u);
        const uint32_t lines = std::min(h - y, 4u);
        for (uint32_t line = 0; line < lines; ++line) {
          std::memcpy(output + (static_cast<size_t>(y + line) * w + x) * 4, block + line * 16, columns * 4);
        }
      }
    }
    output += static_cast<size_t>(w) * h * 4;
  }
  return result;
}
} // namespace aurora::gfx
