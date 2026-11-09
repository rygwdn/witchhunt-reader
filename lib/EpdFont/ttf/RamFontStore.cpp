#include "RamFontStore.h"

#include <Logging.h>
#include <Memory.h>

#include <cstring>

#if defined(BOARD_HAS_PSRAM) && BOARD_HAS_PSRAM
#include <esp_heap_caps.h>
#endif

bool RamFontStore::begin(const uint32_t bytes) {
  end();
  if (bytes == 0) return false;
#if defined(BOARD_HAS_PSRAM) && BOARD_HAS_PSRAM
  // A rebuildable 2 MiB store cannot live on the task stack or in internal RAM. Allocate once per font set.
  buffer_.reset(static_cast<uint8_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
  if (!buffer_) {
    LOG_ERR("RAMFONT", "No PSRAM for %lu font-store bytes", static_cast<unsigned long>(bytes));
    return false;
  }
  std::memset(buffer_.get(), 0xFF, bytes);  // a blank chip
  device_ = makeUniqueNoThrow<RamFlash>(buffer_.get(), bytes);
  if (!device_) {
    buffer_.reset();
    return false;
  }
  bytes_ = bytes;
  return true;
#else
  return false;  // no PSRAM: the book's families go in the font partition
#endif
}

void RamFontStore::end() {
  device_.reset();  // the device reads the buffer: it goes first
#if defined(BOARD_HAS_PSRAM) && BOARD_HAS_PSRAM
  buffer_.reset();
#endif
  bytes_ = 0;
}
