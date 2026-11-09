#pragma once

#include <BoardConfig.h>

#if FREEINK_MCU_S3 && defined(BOARD_HAS_PSRAM)
#define CROSSPOINT_KOREADER_AUTOSYNC 1
#else
#define CROSSPOINT_KOREADER_AUTOSYNC 0
#endif

#if CROSSPOINT_KOREADER_AUTOSYNC

#include <cstdint>
#include <string>

#include "KOReaderCredentialStore.h"
#include "KOReaderSyncClient.h"
#include "ProgressMapper.h"

class AutoSyncState {
  static AutoSyncState instance;

  std::string lastDocPath;
  int32_t lastPushedSpine = -1;
  int32_t lastPushedPage = -1;
  bool pending = false;
  bool lastSyncFailedFlag = false;
  // The stage the recorded failure happened in, the KOReader client error (when the failure came
  // from a sync request) and that request's HTTP status. Persisted, so the reader menu can say why
  // the last sync failed, and survives a reboot.
  uint8_t lastFailureStage_ = 0;
  uint8_t lastFailureError_ = static_cast<uint8_t>(KOReaderSyncClient::OK);
  int16_t lastFailureHttpStatus_ = 0;

  int32_t lastSeenSpine = -2;
  int32_t lastSeenPage = -2;
  int32_t turnsSincePush = 0;
  bool lastNoteWasTurnFlag = false;
  bool dirty = false;

  AutoSyncState() = default;

 public:
  AutoSyncState(const AutoSyncState&) = delete;
  AutoSyncState& operator=(const AutoSyncState&) = delete;

  // Which stage of the sync the recorded failure happened in. Kept small and persisted so the
  // reader menu's Sync tab can say why the last sync failed, not just that it did.
  enum class FailureStage : uint8_t {
    None = 0,
    Pull,           // fetching the remote progress
    Push,           // uploading the local progress
    PushDeferred,   // the push never ran (worker busy / join deadline)
    ManualPreFlight // the manual sync's warmup request failed before the real operation
  };

  static AutoSyncState& getInstance() { return instance; }

  bool saveToFile();
  bool loadFromFile();

  void flush();

  bool isPending() const { return pending; }

  bool isPositionSynced(const std::string& bookPath, int spine, int page) const;

  void noteProgress(const std::string& bookPath, int spine, int page);

  // Nonnegative baseline retains turns recorded while the async push was in flight.
  void markSynced(const std::string& bookPath, int spine, int page, int32_t turnsAtPushStart = -1);

  // Records the last failure with its stage and, when the failure came from a KOReader sync
  // request, the client error and HTTP status. Error OK means "not a KOReader client error"; the
  // menu then describes the stage alone.
  void markSyncFailed(FailureStage stage, KOReaderSyncClient::Error error = KOReaderSyncClient::OK, int httpStatus = 0);
  bool lastSyncFailed() const { return lastSyncFailedFlag; }
  FailureStage lastFailureStage() const { return static_cast<FailureStage>(lastFailureStage_); }
  KOReaderSyncClient::Error lastFailureError() const { return static_cast<KOReaderSyncClient::Error>(lastFailureError_); }
  int lastFailureHttpStatus() const { return lastFailureHttpStatus_; }

  int32_t getTurnsSincePush() const { return turnsSincePush; }
  bool lastNoteWasTurn() const { return lastNoteWasTurnFlag; }

  void seedLastSeen(int spine, int page);
};

#define AUTOSYNC_STATE AutoSyncState::getInstance()

class KOReaderAutoSync {
 public:
  static constexpr unsigned long SLEEP_PUSH_CONNECT_TIMEOUT_MS = 6000;
  static constexpr unsigned long SLEEP_PUSH_JOIN_TIMEOUT_MS = 15000;

  static constexpr unsigned long MIN_INTERVAL_PUSH_GAP_MS = 60 * 1000;

  static bool jobActive();

  static bool heapAllowsBackgroundSession(const char* what);

  static DocumentMatchMethod effectiveMatchMethod(const std::string& epubPath);
  static std::string documentHashFor(const std::string& epubPath);

  static bool pullEnabled();
  static bool sleepPushEnabled();
  static bool intervalPushEnabled();

  static uint64_t pushSilentAsync(const std::string& epubPath, const KOReaderPosition& localKoPos, int spine, int page,
                                  const std::string& title = "", const std::string& authors = "");

  static bool finalizeSilentPush(uint64_t seq);

  static bool stashSleepPush(const std::string& epubPath, const KOReaderPosition& localKoPos, int spine, int page,
                             const std::string& title = "", const std::string& authors = "");
  static uint64_t pushStashedSleepPushAsync();
  static void joinStashedSleepPush(uint64_t seq);
};

#endif
