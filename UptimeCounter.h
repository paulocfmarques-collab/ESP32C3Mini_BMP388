#pragma once

#include <Preferences.h>
#include <stdint.h>

class UptimeCounter {
 public:
  bool begin();
  bool update();
  bool prepareForSleep();

  uint64_t currentSessionSeconds() const;
  uint64_t previousSessionSeconds() const;
  bool hasPreviousSession() const;
  uint64_t previousSessionSeconds(uint8_t index) const;
  uint8_t previousSessionCount() const;

 private:
  Preferences preferences_;
  // Slot 0 is the current checkpoint, followed by three previous sessions.
  uint64_t sessionsMilliseconds_[4] = {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX};
  uint64_t lastSaveAttemptMilliseconds_ = 0;
  bool storageReady_ = false;
};
