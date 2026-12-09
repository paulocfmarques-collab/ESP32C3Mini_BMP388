# Changelog

All notable project changes are documented here.

## Unreleased

### Added

- A 3-second button hold clears uptime records while retaining the last completed session and continuing the current session. The OLED opens the records screen after a successful save.
- Modular BMP388 sensor, OLED display, page-button, serial logger, uptime, and watchdog components.
- Eight OLED screens: live readings, pressure graph, temperature graph, altitude graph, uptime counters, three-session history, reset reason, and battery status.
- Persistent records of the three longest completed sessions, longest first, with a dedicated OLED screen. Existing session history is imported and sorted. The previous-session display remains available independently of the records.
- Battery charge bar, estimated percentage, and voltage from the GPIO0 divider with two 100 kΩ resistors.
- GPIO0 battery diagnostics over Serial and a no-signal indication when the calibrated ADC reading is zero.
- Circular single-button navigation with input debouncing.
- A rolling history of up to 120 sensor readings for graph screens.
- Current and previous session uptime, with a Preferences checkpoint every 60 seconds.
- A 10-second ESP32 task watchdog with panic enabled.
- GitHub-oriented project documentation and a dedicated wiring/pinout guide.

### Changed

- Display the three longest uptimes as `DDdHH:MM:SS`, including seconds. Stored millisecond values retain their full precision.
- Deep sleep for up to 300 seconds after 60 seconds without button interaction. GPIO4 wakes the device early, and each awake button press restarts the timeout. Uptime uses the internal system clock to include actual sleep duration across both timer and button wakes.
- Smooth battery voltage and percentage on the OLED while keeping the Serial readings available before display smoothing.
- Measure session uptime directly with the ESP32-C3 internal timer and retain the 60-second Preferences checkpoints for battery runtime measurements.

### Fixed

- Select the GPIO deep-sleep wakeup API according to the ESP-IDF version, supporting the renamed function in ESP-IDF 6 and the earlier API.
- Calculate altitude from the same pressure sample reported on the OLED and over Serial, avoiding a second sensor read.
- Prevent uptime from counting elapsed time again after a successful Preferences checkpoint. Checkpoints saved by the earlier firmware may still contain inflated durations.

### Notes

- Documented the 18650 cell, TP4056 charger, voltage regulator, and observed battery runtime of about 33 hours.

- Graph history is volatile and is cleared on reboot.
- A sudden power loss can discard up to roughly one awake minute or five sleeping minutes of the current session uptime.
- The firmware reports watchdog and Preferences initialization/write failures over Serial.
