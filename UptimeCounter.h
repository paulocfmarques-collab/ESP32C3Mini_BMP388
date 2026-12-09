#pragma once

#include <Preferences.h>
#include <stdint.h>

class UptimeCounter {
 public:
  bool begin();
  bool update();
  bool prepareForSleep();
  bool clearRecordsKeepingPrevious();

  uint64_t currentSessionSeconds() const;
  uint64_t previousSessionSeconds() const;
  bool hasPreviousSession() const;
  uint64_t longestSessionSeconds(uint8_t index) const;
  uint8_t longestSessionCount() const;

 private:
  Preferences preferences_;
  // Current checkpoint, previous session, then the three longest completed sessions.
  uint64_t sessionsMilliseconds_[5] = {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX};
  uint64_t lastSaveAttemptMilliseconds_ = 0;
  bool storageReady_ = false;
};
