#include <gtest/gtest.h>

#include <string>

#include "lib/Epub/Epub/hyphenation/Hyphenator.h"

TEST(Hyphenator, EachCallUsesItsOwnLanguagePatterns) {
  const std::string word = "condition";
  const auto noPatterns = Hyphenator::breakOffsets(word, false, nullptr);
  const auto english = Hyphenator::breakOffsets(word, false, Hyphenator::forLanguage("en"));
  const auto hebrew = Hyphenator::breakOffsets(word, false, Hyphenator::forLanguage("he"));

  ASSERT_FALSE(english.empty());
  EXPECT_TRUE(noPatterns.empty());
  EXPECT_TRUE(hebrew.empty());
  EXPECT_FALSE(Hyphenator::breakOffsets(word, false, Hyphenator::forLanguage("en")).empty());
}
