#include "UptimeCounter.h"

#include <esp_timer.h>
#include <esp_attr.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <sys/time.h>
#include <algorithm>

namespace {
constexpr char PREFERENCES_NAMESPACE[] = "bmp388";
constexpr char SESSION_KEY[] = "session_ms";
constexpr char HISTORY_KEY[] = "uptime_records";
constexpr char LEGACY_HISTORY_KEY[] = "uptime_history";
constexpr uint64_t SAVE_INTERVAL_MS = 60ULL * 1000ULL;
RTC_DATA_ATTR uint64_t sessionStartedMilliseconds = 0;
RTC_DATA_ATTR bool sleepPrepared = false;

uint64_t clockMilliseconds() {
  timeval now;
  gettimeofday(&now, nullptr);
  return static_cast<uint64_t>(now.tv_sec) * 1000 + now.tv_usec / 1000;
}

uint64_t uptimeMilliseconds() {
  return clockMilliseconds() - sessionStartedMilliseconds;
}
}

bool UptimeCounter::begin() {
  const bool resumeSession = sleepPrepared && esp_reset_reason() == ESP_RST_DEEPSLEEP;
  sleepPrepared = false;
  if (!resumeSession) {
    sessionStartedMilliseconds = clockMilliseconds() -
                                 static_cast<uint64_t>(esp_timer_get_time()) / 1000;
  }
  lastSaveAttemptMilliseconds_ = uptimeMilliseconds();
  storageReady_ = preferences_.begin(PREFERENCES_NAMESPACE, false);
  if (!storageReady_) {
    return false;
  }

  if (preferences_.getBytesLength(HISTORY_KEY) == sizeof(sessionsMilliseconds_)) {
    if (preferences_.getBytes(HISTORY_KEY, sessionsMilliseconds_,
                              sizeof(sessionsMilliseconds_)) != sizeof(sessionsMilliseconds_)) {
      storageReady_ = false;
      return false;
    }
  } else if (preferences_.getBytesLength(LEGACY_HISTORY_KEY) == 4 * sizeof(uint64_t)) {
    uint64_t legacy[4];
    if (preferences_.getBytes(LEGACY_HISTORY_KEY, legacy, sizeof(legacy)) != sizeof(legacy)) {
      storageReady_ = false;
      return false;
    }
    sessionsMilliseconds_[0] = legacy[0];
    sessionsMilliseconds_[1] = legacy[1];
    std::copy(legacy + 1, legacy + 4, sessionsMilliseconds_ + 2);
  } else if (preferences_.isKey(SESSION_KEY)) {
    sessionsMilliseconds_[0] = preferences_.getULong64(SESSION_KEY, 0);
  }

  // Sort migrated records, keeping empty slots at the end.
  const auto longerFirst = [](uint64_t left, uint64_t right) {
    return left != UINT64_MAX && (right == UINT64_MAX || left > right);
  };
  std::sort(sessionsMilliseconds_ + 2, sessionsMilliseconds_ + 5, longerFirst);
  if (!resumeSession && sessionsMilliseconds_[0] != UINT64_MAX) {
    sessionsMilliseconds_[1] = sessionsMilliseconds_[0];
    uint64_t candidate = sessionsMilliseconds_[0];
    for (uint8_t index = 2; index < 5; ++index) {
      if (longerFirst(candidate, sessionsMilliseconds_[index])) {
        std::swap(candidate, sessionsMilliseconds_[index]);
      }
    }
  }

  sessionsMilliseconds_[0] = uptimeMilliseconds();
  return preferences_.putBytes(HISTORY_KEY, sessionsMilliseconds_,
                               sizeof(sessionsMilliseconds_)) == sizeof(sessionsMilliseconds_);
}

bool UptimeCounter::prepareForSleep() {
  sessionsMilliseconds_[0] = uptimeMilliseconds();
  const bool saved = storageReady_ &&
                     preferences_.putBytes(HISTORY_KEY, sessionsMilliseconds_,
                                           sizeof(sessionsMilliseconds_)) ==
                         sizeof(sessionsMilliseconds_);
  // The system clock and the RTC session start survive timer and button wakes.
  sleepPrepared = true;
  return saved;
}

bool UptimeCounter::update() {
  const uint64_t sessionMilliseconds = uptimeMilliseconds();
  if (!storageReady_ ||
      sessionMilliseconds - lastSaveAttemptMilliseconds_ < SAVE_INTERVAL_MS) {
    return true;
  }

  lastSaveAttemptMilliseconds_ = sessionMilliseconds;
  sessionsMilliseconds_[0] = sessionMilliseconds;
  return preferences_.putBytes(HISTORY_KEY, sessionsMilliseconds_,
                               sizeof(sessionsMilliseconds_)) == sizeof(sessionsMilliseconds_);
}

bool UptimeCounter::clearRecordsKeepingPrevious() {
  if (!storageReady_) {
    return false;
  }
  const uint64_t records[5] = {uptimeMilliseconds(), sessionsMilliseconds_[1],
                               sessionsMilliseconds_[1], UINT64_MAX, UINT64_MAX};
  if (preferences_.putBytes(HISTORY_KEY, records, sizeof(records)) != sizeof(records)) {
    return false;
  }
  std::copy(records, records + 5, sessionsMilliseconds_);
  lastSaveAttemptMilliseconds_ = sessionsMilliseconds_[0];
  return true;
}

uint64_t UptimeCounter::currentSessionSeconds() const {
  return uptimeMilliseconds() / 1000;
}

uint64_t UptimeCounter::previousSessionSeconds() const {
  return hasPreviousSession() ? sessionsMilliseconds_[1] / 1000 : 0;
}

bool UptimeCounter::hasPreviousSession() const {
  return sessionsMilliseconds_[1] != UINT64_MAX;
}

uint64_t UptimeCounter::longestSessionSeconds(uint8_t index) const {
  if (index >= longestSessionCount()) {
    return 0;
  }
  return sessionsMilliseconds_[index + 2] / 1000;
}

uint8_t UptimeCounter::longestSessionCount() const {
  uint8_t count = 0;
  while (count < 3 && sessionsMilliseconds_[count + 2] != UINT64_MAX) {
    ++count;
  }
  return count;
}
