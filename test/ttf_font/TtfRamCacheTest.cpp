#include <gtest/gtest.h>

#include <array>
#include <cstring>
#include <vector>

#include "RamFontCache.h"
#include "TtfFont.h"
#include "TtfFontTestUtil.h"
#include "TtfTestUtil.h"

namespace {
struct FontSnapshot {
  std::vector<uint8_t> bytes;
  static bool write(void* context, const void* data, const uint32_t count) {
    auto& bytes = static_cast<FontSnapshot*>(context)->bytes;
    const auto* src = static_cast<const uint8_t*>(data);
    bytes.insert(bytes.end(), src, src + count);
    return true;
  }
  static bool read(void* context, const uint32_t offset, void* data, const uint32_t count) {
    const auto& bytes = static_cast<FontSnapshot*>(context)->bytes;
    if (offset > bytes.size() || count > bytes.size() - offset) return false;
    std::memcpy(data, bytes.data() + offset, count);
    return true;
  }
};

TEST(TtfRamCache, SwitchingAwayAndRestoringKeepsGlyphsKerningAndSkipsTheLoadingPopup) {
  constexpr uint32_t capacity = 2 * 1024 * 1024;
  ttf_test::MemoryFile original;
  original.bytes = ttf_test::readFont("SourceSerif4Caption/SourceSerif4Caption-Regular.ttf");
  ASSERT_FALSE(original.bytes.empty());
  ttf::FileSource sources[4] = {};
  sources[0] = original.source();
  ramfontcache::Key key;
  key.identity[0] = 'A';
  key.scope[0] = 'A';
  FontSnapshot snapshot;
  EpdGlyph metrics{};
  std::vector<uint8_t> bitmap;
  int8_t kerning = 0;
  {
    std::vector<uint8_t> memory(capacity, 0xFF);
    RamFlash ram(memory.data(), capacity);
    TtfFontSet set(ram);
    int busy = 0;
    ASSERT_TRUE(set.load(&sources, 1, key.identity, [&] { ++busy; }));
    EXPECT_EQ(1, busy);
    TtfFont& font = *set.font(0);
    ASSERT_TRUE(font.setBodySize(14));
    const EpdGlyph* glyph = font.glyph(0, 'A');
    ASSERT_NE(nullptr, glyph);
    metrics = *glyph;
    const uint8_t* pixels = nullptr;
    if (!font.ownsBitmap(glyph, pixels)) pixels = font.font(0)->data->bitmap + glyph->dataOffset;
    ASSERT_NE(nullptr, pixels);
    bitmap.assign(pixels, pixels + glyph->dataLength);
    kerning = font.kerning(0, 'A', 'V');
    ASSERT_NE(0, kerning);
    EXPECT_EQ(1u, font.renders());
    ASSERT_TRUE(ramfontcache::save(ram, key, {&snapshot, FontSnapshot::write}));
  }  // all original font objects, mapped pointers and PSRAM are gone

  std::vector<uint8_t> memory(capacity, 0xFF);
  RamFlash ram(memory.data(), capacity);
  // A different book occupies this store between opens of A.
  ttf_test::MemoryFile other;
  other.bytes = ttf_test::readFont("Inter/Inter-Regular.ttf");
  ASSERT_FALSE(other.bytes.empty());
  ttf::FileSource next[4] = {};
  next[0] = other.source();
  uint8_t identityB[16] = {'B'};
  {
    TtfFontSet set(ram);
    ASSERT_TRUE(set.load(&next, 1, identityB, {}));
    ASSERT_TRUE(set.font(0)->setBodySize(14));
    ASSERT_NE(nullptr, set.font(0)->glyph(0, 'A'));
  }
  ASSERT_TRUE(
      ramfontcache::load(ram, key, {&snapshot, static_cast<uint32_t>(snapshot.bytes.size()), FontSnapshot::read}));
  original.failReads = true;  // restored flash-mode font data needs no recopy from its SD source
  TtfFontSet restored(ram);
  int busy = 0;
  ASSERT_TRUE(restored.load(&sources, 1, key.identity, [&] { ++busy; }));
  ASSERT_TRUE(restored.font(0)->setBodySize(14));
  const EpdGlyph* glyph = restored.font(0)->glyph(0, 'A');
  ASSERT_NE(nullptr, glyph);
  EXPECT_EQ(metrics.width, glyph->width);
  EXPECT_EQ(metrics.height, glyph->height);
  EXPECT_EQ(metrics.advanceX, glyph->advanceX);
  const uint8_t* pixels = nullptr;
  if (!restored.font(0)->ownsBitmap(glyph, pixels))
    pixels = restored.font(0)->font(0)->data->bitmap + glyph->dataOffset;
  ASSERT_NE(nullptr, pixels);
  EXPECT_EQ(bitmap, std::vector<uint8_t>(pixels, pixels + glyph->dataLength));
  EXPECT_EQ(kerning, restored.font(0)->kerning(0, 'A', 'V'));
  EXPECT_EQ(0u, restored.font(0)->renders());
  EXPECT_EQ(0u, restored.font(0)->kernLookups());
  EXPECT_EQ(0, busy);
  EXPECT_FALSE(ram.dirty());
}
}  // namespace