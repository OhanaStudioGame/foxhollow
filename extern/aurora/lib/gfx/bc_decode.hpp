#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace aurora::gfx {
enum class BcFormat { Bc1, Bc3, Bc7 };
struct DecodedBc {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t mips = 0;
  std::vector<uint8_t> data;
};
DecodedBc decode_bc(BcFormat format, uint32_t width, uint32_t height, uint32_t mips, std::span<const uint8_t> source,
                    uint32_t maxDimension);
} // namespace aurora::gfx
