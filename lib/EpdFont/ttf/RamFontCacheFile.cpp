#include <HalStorage.h>
#include <Logging.h>

#include <string>

#include "RamFontCache.h"

namespace ramfontcache {
namespace {
bool readFile(void* context, const uint32_t offset, void* data, const uint32_t bytes) {
  auto& file = *static_cast<HalFile*>(context);
  return file.seekSet(offset) && file.read(data, bytes) == static_cast<int>(bytes);
}
bool writeFile(void* context, const void* data, const uint32_t bytes) {
  return static_cast<HalFile*>(context)->write(data, bytes) == bytes;
}
bool readSnapshot(const char* path, const uint32_t capacity, const Key& key, RamFlash* target = nullptr) {
  if (!Storage.exists(path)) return false;
  HalFile file;
  if (!Storage.openFileForRead("RAMFONT", path, file)) return false;
  const uint64_t bytes = file.fileSize64();
  const Input input{&file, static_cast<uint32_t>(bytes), readFile};
  const bool valid = bytes <= UINT32_MAX && (target ? load(*target, key, input) : validate(capacity, key, input));
  file.close();
  return valid;
}

// Recover a transaction interrupted between live->backup and temp->live. A valid live wins; a
// valid backup wins over a missing/torn live. Never discard the backup before checking the live.
bool recover(const char* path, const std::string& backup, const uint32_t capacity, const Key& key) {
  if (!Storage.exists(backup.c_str())) return true;
  if (readSnapshot(path, capacity, key)) return Storage.remove(backup.c_str());
  if (readSnapshot(backup.c_str(), capacity, key)) {
    if (Storage.exists(path) && !Storage.remove(path)) return false;
    return Storage.rename(backup.c_str(), path);
  }
  return Storage.remove(backup.c_str());  // neither file is a usable cache of this set
}
}  // namespace

bool restoreFile(RamFlash& flash, const Key& key, const char* path) {
  // Missing/failed reads must not leave the previous attempt's subset in the device.
  const std::string backup = std::string(path) + ".bak";
  bool restored = readSnapshot(path, flash.size(), key, &flash);
  if (!restored) restored = readSnapshot(backup.c_str(), flash.size(), key, &flash);
  if (!restored) {
    flash.erase(0, flash.size());
    flash.markClean();
    return false;
  }
  // Recovery is best effort here: the restored bytes are usable even on a read-only card.
  recover(path, backup, flash.size(), key);
  LOG_INF("RAMFONT", "Restored book font store: %s", path);
  return true;
}

bool saveFile(RamFlash& flash, const Key& key, const char* path) {
  if (!flash.dirty()) return true;
  const std::string live(path);
  const std::string temporary = live + ".tmp";
  const std::string backup = live + ".bak";
  const size_t slash = live.find_last_of('/');
  if (slash == std::string::npos || !Storage.ensureDirectoryExists(live.substr(0, slash).c_str()) ||
      !recover(path, backup, flash.size(), key))
    return false;
  if (Storage.exists(temporary.c_str()) && !Storage.remove(temporary.c_str())) return false;
  HalFile file;
  if (!Storage.openFileForWrite("RAMFONT", temporary, file)) return false;
  const bool written = save(flash, key, Output{&file, writeFile});
  [[maybe_unused]] const uint32_t bytes = static_cast<uint32_t>(file.fileSize());
  file.flush();
  const bool closed = file.close();
  if (!written || !closed || !readSnapshot(temporary.c_str(), flash.size(), key)) {
    Storage.remove(temporary.c_str());
    return false;
  }
  const bool hadLive = Storage.exists(path);
  if (hadLive && !Storage.rename(path, backup.c_str())) return false;
  if (!Storage.rename(temporary.c_str(), path)) {
    if (hadLive) Storage.rename(backup.c_str(), path);
    return false;
  }
  if (!readSnapshot(path, flash.size(), key)) {
    recover(path, backup, flash.size(), key);
    return false;
  }
  if (Storage.exists(backup.c_str())) Storage.remove(backup.c_str());
  flash.markClean();
  LOG_INF("RAMFONT", "Saved book font store: %lu bytes, %s", static_cast<unsigned long>(bytes), path);
  return true;
}
}  // namespace ramfontcache
