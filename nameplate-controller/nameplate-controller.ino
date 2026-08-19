/**
 * Interactive: Need for Speed - Dino Nameplates (Allosaurus and Ceratosaurus)
 * File: nameplate-controller.ino
 * Description: Basic debounce and machine-gun deterrent firmware for button
 * press, sound + video playback interactivity
 *
 * Author: Isai Sanchez
 * Date: 8-8-26
 * Board: SparkFun Pro Micro ESP32-C3
 * Notes:
 *   - Logging is compiled out of a release build. Ship the exhibit with
 *     -DDEBUG_LEVEL=0 (see README): Serial.print() on this board waits for the
 *     host to accept the text, and on USB power with no monitor open that wait
 *     never ends - the sketch would freeze on its first message and the button
 *     would stop working. At level 0 there is no Serial.begin() at all, so the
 *     hazard cannot exist.
 */

#include "esp_system.h"

#include "src/Config.h"
#include "src/Debug.h"

enum class State : uint8_t {
  WAITING_FOR_PRESS,
  SENDING_PULSE,
  PLAYING,
  COOLING_DOWN
};
State state = State::WAITING_FOR_PRESS;

uint32_t state_start_time = 0;

int buttonReading = HIGH;
int buttonSteady = HIGH;
unsigned long buttonChangeTime = 0;

unsigned long timesTriggered = 0;
unsigned long pressesIgnored = 0;
unsigned long lastHeartbeatTime = 0;

// Why the chip last started. BROWNOUT means the supply dipped, which points at
// wiring or power rather than at this sketch.
int last_reset_reason = 0;

const char *stateName(State which_state) {
  switch (which_state) {
  case State::WAITING_FOR_PRESS:
    return "WAITING_FOR_PRESS";
  case State::SENDING_PULSE:
    return "SENDING_PULSE";
  case State::PLAYING:
    return "PLAYING";
  case State::COOLING_DOWN:
    return "COOLING_DOWN";
  }
  return "UNKNOWN";
}

const char *resetReasonName(int reason) {
  if (reason == ESP_RST_POWERON)
    return "power on";
  if (reason == ESP_RST_EXT)
    return "external reset pin";
  if (reason == ESP_RST_SW)
    return "software restart";
  if (reason == ESP_RST_PANIC)
    return "CRASH (panic)";
  if (reason == ESP_RST_INT_WDT)
    return "interrupt watchdog";
  if (reason == ESP_RST_TASK_WDT)
    return "task watchdog";
  if (reason == ESP_RST_WDT)
    return "watchdog";
  if (reason == ESP_RST_DEEPSLEEP)
    return "woke from deep sleep";
  if (reason == ESP_RST_BROWNOUT)
    return "BROWNOUT (supply dipped)";
  if (reason == ESP_RST_SDIO)
    return "sdio";
  return "unknown";
}

// Logging the time spent in the state we are leaving means pulse width and
// lockout length read straight off the log.
void changeState(State new_state) {
  const uint32_t now = millis();

  DEBUG_PRINTF("[%lu] %s -> %s  after %lu ms\n", (unsigned long)now,
               stateName(state), stateName(new_state),
               (unsigned long)(now - state_start_time));

  state = new_state;
  state_start_time = now;
}

bool buttonWasJustPressed() {
  int nowReading = digitalRead(config::BUTTON_PIN);

  if (nowReading != buttonReading) {
    buttonReading = nowReading;
    buttonChangeTime = millis();
    return false;
  }

  if (buttonReading == buttonSteady)
    return false;
  if (millis() - buttonChangeTime < config::DEBOUNCE_TIME_MS)
    return false;

  buttonSteady = buttonReading;
  return (buttonSteady == LOW);
}

// One place drives both, so the audio and the video stay in step.
void setTriggerOutputs(uint8_t level) {
  digitalWrite(config::AUDIO_TRIGGER_PIN, level);
  digitalWrite(config::VIDEO_TRIGGER_PIN, level);
}

void startPlayback() {
  setTriggerOutputs(config::TRIGGER_ACTIVE);
  timesTriggered = timesTriggered + 1;

  DEBUG_PRINTF("[%lu] triggering audio and video, number %lu\n",
               (unsigned long)millis(), (unsigned long)timesTriggered);

  changeState(State::SENDING_PULSE);
}

void updateStateMachine() {
  unsigned long timeInState = millis() - state_start_time;

  if (state == State::WAITING_FOR_PRESS) {
    // loop() watches the button.
  }

  else if (state == State::SENDING_PULSE) {
    if (timeInState >= config::PULSE_TIME_MS) {
      setTriggerOutputs(config::TRIGGER_IDLE);
      changeState(State::PLAYING);
    }
  }

  // This clock starts when the pulse ends, so the real lockout is
  // BUTTON_LOCKOUT_MS plus the 100 ms pulse (config::TOTAL_LOCKOUT_MS).
  // Erring long is the safe direction.
  else if (state == State::PLAYING) {
    if (timeInState >= config::BUTTON_LOCKOUT_MS) {
      changeState(State::COOLING_DOWN);
    }
  }

  else if (state == State::COOLING_DOWN) {
    if (timeInState >= config::COOLDOWN_TIME_MS) {
      changeState(State::WAITING_FOR_PRESS);
    }
  }
}

// Without this, an untouched but healthy exhibit looks like a dead link. The
// whole body is debug-only, so a release build compiles it away rather than
// running the timer for nothing.
void printHeartbeat() {
#if DEBUG_LEVEL >= 1
  if (millis() - lastHeartbeatTime < config::HEARTBEAT_TIME_MS)
    return;
  lastHeartbeatTime = millis();

  // The last reset reason is repeated here on purpose. A reset drops the USB
  // port, so the startup line is usually gone before the monitor can be
  // reopened; the heartbeat is what you will actually get to read.
  DEBUG_PRINTF("[%lu] alive.  state=%s  button pin=%d  times triggered=%lu  "
               "presses ignored=%lu  last reset=%s\n",
               (unsigned long)millis(), stateName(state),
               digitalRead(config::BUTTON_PIN), (unsigned long)timesTriggered,
               (unsigned long)pressesIgnored,
               resetReasonName(last_reset_reason));
#endif
}

void setup() {
  last_reset_reason = esp_reset_reason();

#if DEBUG_LEVEL >= 1
  Serial.begin(config::SERIAL_BAUD);
  delay(config::SERIAL_SETTLE_MS);

  // Discard text instead of waiting when nothing is reading, so closing the
  // serial monitor cannot freeze a troubleshooting build.
  Serial.setTxTimeoutMs(0);
#endif

  // HIGH before OUTPUT. The other order drives the pins LOW for an instant and
  // fires both devices on every power-up and reset.
  setTriggerOutputs(config::TRIGGER_IDLE);
  pinMode(config::AUDIO_TRIGGER_PIN, OUTPUT);
  pinMode(config::VIDEO_TRIGGER_PIN, OUTPUT);
  setTriggerOutputs(config::TRIGGER_IDLE);

  pinMode(config::BUTTON_PIN, INPUT); // external 10k pullup present

  // Seed from the real level, or a button held down at power-up counts as a
  // fresh press.
  buttonReading = digitalRead(config::BUTTON_PIN);
  buttonSteady = buttonReading;

  state_start_time = millis();

  DEBUG_PRINTLN();
  DEBUG_PRINTLN("=== Need for Speed Nameplate ===");
  DEBUG_PRINTF("last reset: %s\n", resetReasonName(last_reset_reason));
  DEBUG_PRINTF("lockout %lu ms, %lu ms press to press\n",
               (unsigned long)config::BUTTON_LOCKOUT_MS,
               (unsigned long)config::TOTAL_LOCKOUT_MS);
}

void loop() {
  updateStateMachine();
  printHeartbeat();

  // Read the button even when the press will be ignored, so edges are thrown
  // away as they happen instead of queueing up and firing later.
  if (buttonWasJustPressed()) {
    if (state == State::WAITING_FOR_PRESS) {
      startPlayback();
    } else {
      pressesIgnored = pressesIgnored + 1;

      DEBUG_PRINTF("[%lu] press ignored, busy with %s\n",
                   (unsigned long)millis(), stateName(state));
    }
  }
}
