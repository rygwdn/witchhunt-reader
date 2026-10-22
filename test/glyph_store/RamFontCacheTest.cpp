#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "GlyphStoreTestUtil.h"
#include "RamFontCache.h"

namespace {
using namespace glyphstore;
using namespace gst_test;

struct Snapshot {
  std::vector<uint8_t> bytes;
  uint32_t limit = UINT32_MAX;
  static bool write(void* ctx, const void* data, const uint32_t count) {
    auto& self = *static_cast<Snapshot*>(ctx);
    if (count > self.limit - std::min(self.limit, static_cast<uint32_t>(self.bytes.size()))) return false;
    const auto* begin = static_cast<const uint8_t*>(data);
    self.bytes.insert(self.bytes.end(), begin, begin + count);
    return true;
  }
  static bool read(void* ctx, const uint32_t offset, void* data, const uint32_t count) {
    const auto& self = *static_cast<Snapshot*>(ctx);
    if (offset > self.bytes.size() || count > self.bytes.size() - offset) return false;
    std::memcpy(data, self.bytes.data() + offset, count);
    return true;
  }
  ramfontcache::Input input() { return {this, static_cast<uint32_t>(bytes.size()), read}; }
  ramfontcache::Output output() { return {this, write}; }
};

class RamFontCacheTest : public ::testing::Test {
 protected:
  void SetUp() override {
    std::memcpy(key.identity, kIdentityA, sizeof key.identity);
    key.scope[0] = 1;
    ASSERT_TRUE(installAndOpen(store, smallLayout()));
    alignas(4) uint8_t batchBytes[256];
    GlyphBatch batch(batchBytes, sizeof batchBytes);
    ASSERT_TRUE(stage(batch, makeKey('A', 0, 0), 9, 12));
    ASSERT_EQ(Commit::Stored, store.commit(batch));
    ASSERT_TRUE(store.storePair('A', 'V', 0, 0, -74));
    store.close();
    ASSERT_TRUE(ramfontcache::save(flash, key, snapshot.output()));
  }
  void expectRejected(Snapshot& bad, const ramfontcache::Key& wanted) {
    EXPECT_FALSE(ramfontcache::load(flash, wanted, bad.input()));
    EXPECT_FALSE(flash.dirty());
    EXPECT_TRUE(std::all_of(bytes.begin(), bytes.end(), [](uint8_t b) { return b == 0xFF; }));
  }
  std::vector<uint8_t> bytes = std::vector<uint8_t>(kFlashBytes, 0xFF);
  RamFlash flash{bytes.data(), kFlashBytes};
  FlashGlyphStore store{flash};
  ramfontcache::Key key;
  Snapshot snapshot;
};

TEST_F(RamFontCacheTest, RestoresGlyphsKerningAndFaceIndicesIntoANewBlankDevice) {
  std::fill(bytes.begin(), bytes.end(), 0xFF);
  ASSERT_TRUE(ramfontcache::load(flash, key, snapshot.input()));
  ASSERT_EQ(OpenResult::Ready, store.open(key.identity));
  ASSERT_TRUE(claimTestSizes(store));
  EXPECT_TRUE(storedIntact(store, makeKey('A', 0, 0), 9, 12));
  int16_t units = 0;
  ASSERT_TRUE(store.findPair('A', 'V', 0, 0, &units));
  EXPECT_EQ(-74, units);
  EXPECT_FALSE(flash.dirty());
  // Only occupied sectors are saved; the unused log/space is not SD traffic.
  EXPECT_LT(snapshot.bytes.size(), kFlashBytes / 2);
}

TEST_F(RamFontCacheTest, DifferentSourceScopeAndFontIdentityCannotReuseAnotherBooksStore) {
  auto wanted = key;
  wanted.scope[0] ^= 1;
  expectRejected(snapshot, wanted);
  wanted = key;
  wanted.identity[0] ^= 1;
  expectRejected(snapshot, wanted);
}

TEST_F(RamFontCacheTest, CorruptionAndTruncationNeverLeaveAPartialStore) {
  for (const size_t offset : {size_t{0}, size_t{8}, size_t{64 + 4 + 100}, snapshot.bytes.size() - 1}) {
    auto bad = snapshot;
    bad.bytes[offset] ^= 0x80;
    expectRejected(bad, key);
  }
  for (const size_t length : {size_t{0}, size_t{63}, snapshot.bytes.size() - 4, snapshot.bytes.size() - 1}) {
    auto bad = snapshot;
    bad.bytes.resize(length);
    expectRejected(bad, key);
  }
}

TEST_F(RamFontCacheTest, WrongCapacityAndDuplicateOrOutOfRangeSectorsAreRefused) {
  std::vector<uint8_t> smaller(kFlashBytes / 2, 0xFF);
  RamFlash other(smaller.data(), static_cast<uint32_t>(smaller.size()));
  EXPECT_FALSE(ramfontcache::load(other, key, snapshot.input()));
  for (const uint32_t offset : {0u, kFlashBytes, 1u}) {
    auto bad = snapshot;
    // The second record cannot repeat the first (sector zero), exceed the store, or be unaligned.
    const size_t record = 64 + 4 + kSectorBytes;
    for (int i = 0; i < 4; ++i) bad.bytes[record + i] = static_cast<uint8_t>(offset >> (8 * i));
    expectRejected(bad, key);
  }
}

TEST_F(RamFontCacheTest, AShortWriteIsNotAUsableSnapshotAndDoesNotMarkTheRunningStoreClean) {
  Snapshot cut;
  cut.limit = 64 + kSectorBytes;
  EXPECT_TRUE(flash.dirty());
  EXPECT_FALSE(ramfontcache::save(flash, key, cut.output()));
  EXPECT_TRUE(flash.dirty());
  EXPECT_FALSE(ramfontcache::validate(flash.size(), key, cut.input()));
}

TEST_F(RamFontCacheTest, OnlyRealSuccessfulMutationsDirtyARestoredStore) {
  ASSERT_TRUE(ramfontcache::load(flash, key, snapshot.input()));
  const uint8_t value = bytes[0];
  ASSERT_TRUE(flash.program(0, &value, 1));
  EXPECT_FALSE(flash.dirty());
  EXPECT_FALSE(flash.program(flash.size(), &value, 1));
  EXPECT_FALSE(flash.erase(1, kSectorBytes));
  EXPECT_FALSE(flash.dirty());
  const uint8_t zero = 0;
  ASSERT_TRUE(flash.program(kFlashBytes - 1, &zero, 1));
  EXPECT_TRUE(flash.dirty());
  flash.markClean();
  ASSERT_TRUE(flash.erase(kFlashBytes - kSectorBytes, kSectorBytes));
  EXPECT_TRUE(flash.dirty());
  flash.markClean();
  ASSERT_TRUE(flash.erase(kFlashBytes - kSectorBytes, kSectorBytes));
  EXPECT_FALSE(flash.dirty());
}
}  // namespace
