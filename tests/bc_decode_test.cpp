#include "../extern/aurora/lib/gfx/bc_decode.hpp"
#include <algorithm>
#include <cassert>
#include <vector>

using namespace aurora::gfx;

namespace {
std::vector<uint8_t> repeat(std::vector<uint8_t> block, size_t count) {
  std::vector<uint8_t> out;
  while (count-- > 0) out.insert(out.end(), block.begin(), block.end());
  return out;
}
bool solid(const std::vector<uint8_t>& data, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  for (size_t i = 0; i < data.size(); i += 4)
    if (data[i] != r || data[i + 1] != g || data[i + 2] != b || data[i + 3] != a) return false;
  return !data.empty();
}
} // namespace

int main() {
  const std::vector<uint8_t> red{0x00, 0xF8, 0x00, 0x00, 0, 0, 0, 0};
  auto result = decode_bc(BcFormat::Bc1, 8, 8, 4, repeat(red, 4 + 1 + 1 + 1), 2048);
  assert(result.width == 8 && result.height == 8 && result.mips == 4);
  assert(result.data.size() == (64 + 16 + 4 + 1) * 4 && solid(result.data, 255, 0, 0, 255));

  result = decode_bc(BcFormat::Bc1, 8, 8, 4, repeat(red, 7), 4);
  assert(result.width == 4 && result.height == 4 && result.mips == 3 && result.data.size() == 21 * 4);

  std::vector<uint8_t> half{0x80, 0x80, 0, 0, 0, 0, 0, 0};
  half.insert(half.end(), red.begin(), red.end());
  result = decode_bc(BcFormat::Bc3, 4, 4, 1, half, 2048);
  assert(solid(result.data, 255, 0, 0, 128));

  std::vector<uint8_t> white{0x40, 0xC0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0, 0, 0, 0, 0, 0, 0};
  result = decode_bc(BcFormat::Bc7, 4, 4, 1, white, 2048);
  assert(result.data.size() == 64);

  assert(decode_bc(BcFormat::Bc1, 8, 8, 4, repeat(red, 6), 2048).data.empty());
  assert(decode_bc(BcFormat::Bc1, 0, 8, 1, red, 2048).data.empty());
  assert(decode_bc(BcFormat::Bc7, 4, 4, 16, white, 2048).data.empty());
}
