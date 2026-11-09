#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "HyphenationCommon.h"

class LanguageHyphenator;

class Hyphenator {
 public:
  struct BreakInfo {
    size_t byteOffset;            // Byte position inside the UTF-8 word where a break may occur.
    bool requiresInsertedHyphen;  // true = a visible '-' must be rendered at the break (pattern/fallback breaks).
                                  // false = break occurs at an existing visible separator boundary
                                  //         (explicit '-' or eligible apostrophe contraction boundary).
  };

  // Returns byte offsets where the word may be hyphenated, using the caller's language patterns.
  //
  // Break sources (in priority order):
  //   1. Explicit hyphens already present in the word (e.g. '-' or soft-hyphen U+00AD).
  //   2. Apostrophe contractions between letters.
  //   3. Language-specific Liang patterns.
  //   4. Fallback every-N-chars splitting when includeFallback is true and no pattern breaks
  //      were found.
  //
  // A null hyphenator means the language has no patterns: only explicit hyphens and fallback
  // splitting remain.
  static std::vector<BreakInfo> breakOffsets(const std::string& word, bool includeFallback,
                                             const LanguageHyphenator* hyphenator);

  // breakOffsets' working memory: the word's code points, the language's break indexes and the breaks found. A layout
  // keeps one (ParsedText::LayoutScratch) and hands it to every word it hyphenates, so a word costs no allocations
  // once these have grown to the longest word so far.
  struct Scratch {
    std::vector<CodepointInfo> cps;
    std::vector<size_t> indexes;
    std::vector<BreakInfo> breaks;
    // Gives every buffer back (swap: shrink_to_fit frees nothing under -fno-exceptions).
    void release();
    // Keeps the buffers while they hold a word of up to kKeptCodepoints, and gives them back once a longer one grew
    // them: a long token's buffers would otherwise stay for the rest of the pass, beside the lines it lays out.
    static constexpr size_t kKeptCodepoints = 16;
    void trim() {
      if (cps.capacity() > kKeptCodepoints || indexes.capacity() > kKeptCodepoints ||
          breaks.capacity() > kKeptCodepoints) {
        release();
      }
    }
  };
  // Reuses caller-owned layout scratch while keeping language selection local to the caller.
  static void breakOffsets(const std::string& word, bool includeFallback, const LanguageHyphenator* hyphenator,
                           Scratch& scratch);

  // Where a line may end inside the Myanmar text of `word`, in ascending order, none drawing a hyphen: between two
  // syllables of a run, where the fallback's rule allows a cut (myanmar::breakAllowed), whatever the hyphenation
  // setting. Burmese writes no spaces between words, so a phrase is split at a line end as a Hangul word is
  // (the Myanmar design's PR 3). Empty for a word without Myanmar text, and between Myanmar and another script.
  static std::vector<BreakInfo> myanmarLineEndBreaks(const std::string& word);

  // Where `word` may be cut when nothing else lets it fit a line: between any two of its code points but inside an
  // Indic syllable, an Arabic cluster or a Myanmar syllable (the fallback's rule), none drawing a hyphen. A token of
  // text that keeps its spaces (CSS white-space: pre) is cut here, as CSS's overflow-wrap cuts, not at its syllables.
  static std::vector<BreakInfo> anywhereBreaks(const std::string& word);

  // The patterns for a language tag ("en", "en-US", "eng"), null when they are unavailable.
  // TypographyProfile keeps the selected pointer and layout passes it explicitly to breakOffsets().
  static const LanguageHyphenator* forLanguage(const std::string& lang);
  // The code of the language a tag hyphenates by ("de" for "de-AT" or "ger"), whether or not its patterns are
  // available; null when the firmware does not hyphenate the language. Names its pack (hyph-<code>.cphyph).
  static const char* languageCode(const std::string& lang);
  // The patterns' part of a section's cache key for a book in this language (hyphenationLayoutKey in
  // LanguageRegistry.h): 0 for the patterns the image carried before packs. 0 with hyphenation off, without asking
  // the pack provider (which maps the trie on the X3 and X4): such a layout keeps its key whatever pack is installed.
  static uint32_t layoutKey(const std::string& lang, bool hyphenationEnabled);
};
