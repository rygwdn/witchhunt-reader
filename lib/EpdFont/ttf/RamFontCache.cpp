#include "RamFontCache.h"

#include <Memory.h>

#include <array>
#include <cstring>

#include "GlyphStoreFormat.h"

namespace ramfontcache {
namespace {
constexpr uint32_t kBlockBytes = NorFlash::kSectorBytes;
constexpr uint32_t kMaxBytes = 2 * 1024 * 1024;
constexpr uint32_t kHeaderBytes = 64;
constexpr uint32_t kVersion = 1;
constexpr uint8_t kMagic[8] = {'C', 'P', 'R', 'A', 'M', 'F', '0', '1'};
using Block = std::array<uint8_t, kBlockBytes>;

void put32(uint8_t* dst, uint32_t value) {
  for (uint8_t i = 0; i < 4; ++i) dst[i] = static_cast<uint8_t>(value >> (8 * i));
}
uint32_t get32(const uint8_t* src) {
  uint32_t value = 0;
  for (uint8_t i = 0; i < 4; ++i) value |= static_cast<uint32_t>(src[i]) << (8 * i);
  return value;
}
bool validCapacity(const uint32_t bytes) { return bytes > 0 && bytes <= kMaxBytes && bytes % kBlockBytes == 0; }
bool erased(const uint8_t* data) {
  for (uint32_t i = 0; i < kBlockBytes; ++i) {
    if (data[i] != 0xFF) return false;
  }
  return true;
}

bool decode(const uint32_t capacity, const Key& key, const Input& input, RamFlash* target) {
  if (!validCapacity(capacity) || input.bytes < kHeaderBytes + 4) return false;
  uint8_t header[kHeaderBytes];
  if (!input.read(input.context, 0, header, sizeof header) || std::memcmp(header, kMagic, sizeof kMagic) != 0 ||
      get32(header + 8) != kVersion || get32(header + 12) != capacity || get32(header + 16) != kBlockBytes ||
      get32(header + 24) != glyphstore::kFormatVersion || get32(header + 28) != RamFlash::kMapPages ||
      std::memcmp(header + 32, key.identity, sizeof key.identity) != 0 ||
      std::memcmp(header + 48, key.scope, sizeof key.scope) != 0)
    return false;
  const uint32_t count = get32(header + 20);
  if (count > capacity / kBlockBytes || input.bytes != kHeaderBytes + count * (4 + kBlockBytes) + 4) return false;
  // One sector of scratch on the heap, not another copy of the PSRAM store or a 4 KB stack frame.
  const auto block = makeUniqueNoThrow<Block>();
  if (!block) return false;
  uint32_t check = glyphstore::fnv1a(header, sizeof header);
  uint32_t pos = kHeaderBytes;
  uint32_t previous = 0;
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t encoded[4];
    if (!input.read(input.context, pos, encoded, sizeof encoded)) return false;
    const uint32_t offset = get32(encoded);
    if (offset % kBlockBytes != 0 || offset > capacity - kBlockBytes || (i > 0 && offset <= previous)) return false;
    pos += sizeof encoded;
    if (!input.read(input.context, pos, block->data(), kBlockBytes)) return false;
    check = glyphstore::fnv1a(encoded, sizeof encoded, check);
    check = glyphstore::fnv1a(block->data(), kBlockBytes, check);
    if (target && !target->program(offset, block->data(), kBlockBytes)) return false;
    previous = offset;
    pos += kBlockBytes;
  }
  uint8_t encoded[4];
  return input.read(input.context, pos, encoded, sizeof encoded) && get32(encoded) == check;
}
}  // namespace

bool save(RamFlash& flash, const Key& key, const Output& output) {
  if (!validCapacity(flash.size())) return false;
  // Remember occupied sectors during one scan; no second all-erased scan on the write pass.
  std::array<uint8_t, kMaxBytes / kBlockBytes / 8> occupied{};
  uint32_t count = 0;
  for (uint32_t b = 0; b < flash.size() / kBlockBytes; ++b) {
    const uint8_t* data = flash.map(b * kBlockBytes, kBlockBytes);
    if (!data) return false;
    if (!erased(data)) {
      occupied[b / 8] |= static_cast<uint8_t>(1u << (b % 8));
      ++count;
    }
  }
  uint8_t header[kHeaderBytes] = {};
  std::memcpy(header, kMagic, sizeof kMagic);
  put32(header + 8, kVersion);
  put32(header + 12, flash.size());
  put32(header + 16, kBlockBytes);
  put32(header + 20, count);
  put32(header + 24, glyphstore::kFormatVersion);
  put32(header + 28, RamFlash::kMapPages);
  std::memcpy(header + 32, key.identity, sizeof key.identity);
  std::memcpy(header + 48, key.scope, sizeof key.scope);
  if (!output.write(output.context, header, sizeof header)) return false;
  uint32_t check = glyphstore::fnv1a(header, sizeof header);
  for (uint32_t b = 0; b < flash.size() / kBlockBytes; ++b) {
    if ((occupied[b / 8] & (1u << (b % 8))) == 0) continue;
    uint8_t encoded[4];
    put32(encoded, b * kBlockBytes);
    const uint8_t* data = flash.map(b * kBlockBytes, kBlockBytes);
    check = glyphstore::fnv1a(encoded, sizeof encoded, check);
    check = glyphstore::fnv1a(data, kBlockBytes, check);
    if (!output.write(output.context, encoded, sizeof encoded) || !output.write(output.context, data, kBlockBytes))
      return false;
  }
  uint8_t encoded[4];
  put32(encoded, check);
  return output.write(output.context, encoded, sizeof encoded);
}

bool load(RamFlash& flash, const Key& key, const Input& input) {
  if (!validCapacity(flash.size()) || !flash.erase(0, flash.size())) return false;
  const bool loaded = decode(flash.size(), key, input, &flash);
  if (!loaded) flash.erase(0, flash.size());
  flash.markClean();
  return loaded;
}

bool validate(const uint32_t capacity, const Key& key, const Input& input) {
  return decode(capacity, key, input, nullptr);
}
}  // namespace ramfontcache
