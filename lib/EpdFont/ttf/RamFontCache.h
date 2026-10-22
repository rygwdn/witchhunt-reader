#pragma once

#include <cstdint>

#include "RamFlash.h"

// A portable, sparse image of the byte-addressed store, not of its live C++ objects.
namespace ramfontcache {
struct Key {
  uint8_t identity[16] = {};
  uint8_t scope[16] = {};  // source paths: equal basenames/stamps in different books are not equal fonts
};

struct Input {
  void* context;
  uint32_t bytes;
  bool (*read)(void* context, uint32_t offset, void* data, uint32_t bytes);
};
struct Output {
  void* context;
  bool (*write)(void* context, const void* data, uint32_t bytes);
};

// Save only non-erased sectors. No duplicate store allocation; bounded working memory.
bool save(RamFlash& flash, const Key& key, const Output& output);
// A failed load leaves a blank, clean device, never a partly restored store.
bool load(RamFlash& flash, const Key& key, const Input& input);
// Validate a staged file without changing the running store.
bool validate(uint32_t capacity, const Key& key, const Input& input);

// Firmware SD adapter. Publish a validated staging file with FAT backup recovery.
// Save is a no-op for a clean store. Call only after its rendering users have stopped.
bool restoreFile(RamFlash& flash, const Key& key, const char* path);
bool saveFile(RamFlash& flash, const Key& key, const char* path);
}  // namespace ramfontcache
