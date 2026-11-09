// Cover for CrossPointSettings::enforceMinimumFontSize: when on, no main-text block or word
// may render smaller than the body size. Superscript/subscript remain deliberately smaller.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <regex>
#include <sstream>
#include <string>

#include "PipelineRunner.h"

namespace fs = std::filesystem;

namespace {
const std::string kFixture = std::string(CORPUS_DIR) + "/test_font_sizes.epub";

std::string dumpWith(bool enforceMinimumFontSize, const std::string& tag) {
  const auto dir = fs::temp_directory_path() / "minimum_font_size_test" / tag;
  fs::remove_all(dir);
  fs::create_directories(dir);
  pipeline_harness::Profile profile;
  profile.enforceMinimumFontSize = enforceMinimumFontSize;
  std::ostringstream out;
  const bool ok = pipeline_harness::runAndDump(kFixture, dir.string(), profile, out);
  EXPECT_TRUE(ok) << "pipeline failed for " << kFixture << "\n" << out.str();
  return out.str();
}

float extremeBlockMultiplier(const std::string& dump, bool maximum) {
  static const std::regex re(R"(mult=(-?\d+\.\d+))");
  float value = maximum ? 1.0f : 1.0f;
  for (auto it = std::sregex_iterator(dump.begin(), dump.end(), re); it != std::sregex_iterator(); ++it) {
    const float next = std::stof((*it)[1].str());
    value = maximum ? std::max(value, next) : std::min(value, next);
  }
  return value;
}

constexpr int kSupBit = 16;
constexpr int kSubBit = 32;
int minimumWordSizePct(const std::string& dump, bool supSub) {
  static const std::regex re(R"(s=(\d+) z=(\d+))");
  int value = 100;
  for (auto it = std::sregex_iterator(dump.begin(), dump.end(), re); it != std::sregex_iterator(); ++it) {
    const int style = std::stoi((*it)[1].str());
    const bool isSupSub = (style & (kSupBit | kSubBit)) != 0;
    if (isSupSub != supSub) continue;
    value = std::min(value, std::stoi((*it)[2].str()));
  }
  return value;
}
}  // namespace

TEST(MinimumFontSizeTest, EnabledFloorsMainTextAndBlocksButPreservesSupSubAndUpsizing) {
  const std::string off = dumpWith(false, "off");
  const std::string on = dumpWith(true, "on");
  ASSERT_LT(extremeBlockMultiplier(off, false), 1.0f);
  ASSERT_LT(minimumWordSizePct(off, false), 100);
  ASSERT_LT(minimumWordSizePct(off, true), 100);
  EXPECT_GE(extremeBlockMultiplier(on, false), 1.0f);
  EXPECT_GE(minimumWordSizePct(on, false), 100);
  EXPECT_LT(minimumWordSizePct(on, true), 100);
  EXPECT_EQ(minimumWordSizePct(on, true), minimumWordSizePct(off, true));
  EXPECT_FLOAT_EQ(extremeBlockMultiplier(on, true), extremeBlockMultiplier(off, true));
}
