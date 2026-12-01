#include "UptimeCounter.h"

#include <esp_timer.h>
#include <esp_attr.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <sys/time.h>

namespace {
constexpr char PREFERENCES_NAMESPACE[] = "bmp388";
constexpr char SESSION_KEY[] = "session_ms";
constexpr char HISTORY_KEY[] = "uptime_history";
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
  } else if (preferences_.isKey(SESSION_KEY)) {
    sessionsMilliseconds_[0] = preferences_.getULong64(SESSION_KEY, 0);
  }

  if (!resumeSession && sessionsMilliseconds_[0] != UINT64_MAX) {
    for (uint8_t index = 3; index > 0; --index) {
      sessionsMilliseconds_[index] = sessionsMilliseconds_[index - 1];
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

uint64_t UptimeCounter::currentSessionSeconds() const {
  return uptimeMilliseconds() / 1000;
}

uint64_t UptimeCounter::previousSessionSeconds() const {
  return previousSessionSeconds(0);
}

bool UptimeCounter::hasPreviousSession() const {
  return previousSessionCount() > 0;
}

uint64_t UptimeCounter::previousSessionSeconds(uint8_t index) const {
  if (index >= previousSessionCount()) {
    return 0;
  }
  return sessionsMilliseconds_[index + 1] / 1000;
}

uint8_t UptimeCounter::previousSessionCount() const {
  uint8_t count = 0;
  while (count < 3 && sessionsMilliseconds_[count + 1] != UINT64_MAX) {
    ++count;
  }
  return count;
}
