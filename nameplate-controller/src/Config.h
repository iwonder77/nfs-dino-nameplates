#pragma once
/**
 * Config.h
 *
 * Pins, polarity, and timing for the nameplate controller.
 * - include this, then use config::XXXXX
 * - units are encoded in the name (e.g. _MS)
 */

#include <Arduino.h>

namespace config {

// ----- TIMING -----
// The entire safety net against a visitor restarting the show part way
// through. Neither the audio module nor the BrightSign reports back to us, so
// the lockout is nothing but a timer: set it to whichever is longer, the video
// or the audio.
constexpr uint32_t BUTTON_LOCKOUT_MS = 5500;

constexpr uint16_t DEBOUNCE_TIME_MS = 25;
constexpr uint16_t PULSE_TIME_MS = 100;
constexpr uint16_t COOLDOWN_TIME_MS = 1000;
constexpr uint16_t HEARTBEAT_TIME_MS = 10000;

// The pulse ends before the lockout clock starts, so the wall-clock gap
// between two accepted presses is the sum of all three. Erring long is the
// safe direction.
constexpr uint32_t TOTAL_LOCKOUT_MS =
    PULSE_TIME_MS + BUTTON_LOCKOUT_MS + COOLDOWN_TIME_MS;

// ----- PINS -----
// GPIO2, GPIO8 and GPIO9 are strapping pins on the C3 and are sampled at
// reset, so nothing that idles or pulses LOW belongs on them. A2 is GPIO2,
// which must be HIGH at reset or the chip will not boot at all. A0 and A4 are
// GPIO0 and GPIO4 and have no boot role. A1, A2 and A3 are free.
constexpr uint8_t BUTTON_PIN = 5;
constexpr uint8_t AUDIO_TRIGGER_PIN = A0;
constexpr uint8_t VIDEO_TRIGGER_PIN = A4;

static_assert(AUDIO_TRIGGER_PIN != 2 && AUDIO_TRIGGER_PIN != 8 &&
                  AUDIO_TRIGGER_PIN != 9,
              "audio trigger is on an ESP32-C3 strapping pin");
static_assert(VIDEO_TRIGGER_PIN != 2 && VIDEO_TRIGGER_PIN != 8 &&
                  VIDEO_TRIGGER_PIN != 9,
              "video trigger is on an ESP32-C3 strapping pin");

// Both trigger inputs have pull-up resistors at the device end. Those hold the
// lines idle through the few hundred milliseconds of bootloader time before
// setup() runs, which is the window the digitalWrite-before-pinMode ordering
// in setup() cannot reach.
constexpr uint8_t TRIGGER_IDLE = HIGH;
constexpr uint8_t TRIGGER_ACTIVE = LOW;

// ----- WATCHDOG -----
// A reboot is a poor recovery, but it beats a dark exhibit. The loop is
// non-blocking, so reaching the feed in loop() every pass is the proof that
// the firmware is still turning over.
constexpr uint32_t WATCHDOG_TIMEOUT_MS = 5000;

// ----- SERIAL (debug builds only) -----
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr uint32_t SERIAL_SETTLE_MS = 1000;

} // namespace config
