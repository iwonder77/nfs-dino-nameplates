/**
 * Interactive: Need for Speed - Dino Nameplates (Allosaurus and Ceratosaurus)
 * File: nameplate-controller.ino
 * Description: Basic debounce and machine-gun deterrent firmware for button
 * press, sound + video playback interactivity
 */
/*
  Allosaurus Nameplate - visitor button plays a sound and a video.
  Board: SparkFun Pro Micro ESP32-C3

    Pin 5   button to GND
    Pin A0  audio module trigger, active LOW
    Pin A4  BrightSign GPIO trigger, active LOW

  Pin choice matters here. GPIO2, GPIO8 and GPIO9 are strapping pins on the
  C3 and are sampled at reset, so nothing that idles or pulses LOW belongs on
  them. A2 is GPIO2, which must be HIGH at reset or the chip will not boot at
  all. A0 and A4 are GPIO0 and GPIO4 and have no boot role. A1, A2 and A3 are
  free.

  Both trigger inputs have pull-up resistors at the device end. Those hold the
  lines idle through the few hundred milliseconds of bootloader time before
  setup() runs, which is the window the digitalWrite-before-pinMode trick in
  setup() cannot reach.

  Neither device reports back to us now, so the lockout after a press is
  nothing but a timer. VIDEO_TIME is the entire safety net: set it too short
  and a visitor can restart the show part way through. Set it to whichever is
  longer, the video or the audio.
*/

#include "esp_system.h" // esp_reset_reason()

// ---------------------------------------------------------------------------
// SET THIS BEFORE UPLOADING. The two exhibits run different videos and so need
// different lockouts. Any value other than 1 or 2 fails to compile on purpose.
// 1 == ALLOSAURUS
// 2 == CERATOSAURUS
// #define EXHIBIT 2
//
// #if EXHIBIT == 1
// const unsigned long VIDEO_TIME = 6000;
// #elif EXHIBIT == 2
// const unsigned long VIDEO_TIME = 6000;
// #else
// #error "Set EXHIBIT to 1 or 2 before uploading."
// #endif
const unsigned long VIDEO_TIME =
    5500; // real video length is 5s, added 0.5s buffer
// ---------------------------------------------------------------------------

// 1 for bench work, 0 for the installed exhibit.
//
// This must be 0 on the floor. Serial.print() on this board waits for the
// host to accept the text, and on USB power with no serial monitor open that
// wait never ends: the sketch freezes on the first message and the button
// stops working. The prints live inside "if (DEBUG_SERIAL)" blocks rather
// than being commented out so they always compile and cannot rot.
const int DEBUG_SERIAL = 0;

const int BUTTON_PIN = 5;
const int AUDIO_TRIGGER_PIN = A0;
const int VIDEO_TRIGGER_PIN = A4;

const int TRIGGER_IDLE = HIGH;
const int TRIGGER_ACTIVE = LOW;

const unsigned long DEBOUNCE_TIME = 25;
const unsigned long PULSE_TIME = 100;
const unsigned long COOLDOWN_TIME =
    1000; // quiet gap once the media has finished
const unsigned long HEARTBEAT_TIME = 10000;

const int WAITING_FOR_PRESS = 0;
const int SENDING_PULSE = 1;
const int PLAYING = 2;
const int COOLING_DOWN = 3;

int state = WAITING_FOR_PRESS;
unsigned long stateStartTime = 0;

int buttonReading = HIGH;
int buttonSteady = HIGH;
unsigned long buttonChangeTime = 0;

unsigned long timesTriggered = 0;
unsigned long pressesIgnored = 0;
unsigned long lastHeartbeatTime = 0;

// Why the chip last started. BROWNOUT means the supply dipped, which points at
// wiring or power rather than at this sketch.
int lastResetReason = 0;

// Only call from inside an "if (DEBUG_SERIAL)" block.
void printTime() {
  Serial.print("[");
  Serial.print(millis());
  Serial.print("] ");
}

const char *stateName(int whichState) {
  if (whichState == WAITING_FOR_PRESS)
    return "WAITING_FOR_PRESS";
  if (whichState == SENDING_PULSE)
    return "SENDING_PULSE";
  if (whichState == PLAYING)
    return "PLAYING";
  if (whichState == COOLING_DOWN)
    return "COOLING_DOWN";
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
void changeState(int newState) {
  if (DEBUG_SERIAL) {
    printTime();
    Serial.print(stateName(state));
    Serial.print(" -> ");
    Serial.print(stateName(newState));
    Serial.print("  after ");
    Serial.print(millis() - stateStartTime);
    Serial.println(" ms");
  }

  state = newState;
  stateStartTime = millis();
}

bool buttonWasJustPressed() {
  int nowReading = digitalRead(BUTTON_PIN);

  if (nowReading != buttonReading) {
    buttonReading = nowReading;
    buttonChangeTime = millis();
    return false;
  }

  if (buttonReading == buttonSteady)
    return false;
  if (millis() - buttonChangeTime < DEBOUNCE_TIME)
    return false;

  buttonSteady = buttonReading;
  return (buttonSteady == LOW);
}

// One place drives both, so the audio and the video stay in step.
void setTriggerOutputs(int level) {
  digitalWrite(AUDIO_TRIGGER_PIN, level);
  digitalWrite(VIDEO_TRIGGER_PIN, level);
}

void startPlayback() {
  setTriggerOutputs(TRIGGER_ACTIVE);
  timesTriggered = timesTriggered + 1;

  if (DEBUG_SERIAL) {
    printTime();
    Serial.print("triggering audio and video, number ");
    Serial.println(timesTriggered);
  }

  changeState(SENDING_PULSE);
}

void updateStateMachine() {
  unsigned long timeInState = millis() - stateStartTime;

  if (state == WAITING_FOR_PRESS) {
    // loop() watches the button.
  }

  else if (state == SENDING_PULSE) {
    if (timeInState >= PULSE_TIME) {
      setTriggerOutputs(TRIGGER_IDLE);
      changeState(PLAYING);
    }
  }

  // This clock starts when the pulse ends, so the real lockout is VIDEO_TIME
  // plus the 100 ms pulse. Erring long is the safe direction.
  else if (state == PLAYING) {
    if (timeInState >= VIDEO_TIME) {
      changeState(COOLING_DOWN);
    }
  }

  else if (state == COOLING_DOWN) {
    if (timeInState >= COOLDOWN_TIME) {
      changeState(WAITING_FOR_PRESS);
    }
  }
}

// Without this, an untouched but healthy exhibit looks like a dead link.
void printHeartbeat() {
  if (!DEBUG_SERIAL)
    return;
  if (millis() - lastHeartbeatTime < HEARTBEAT_TIME)
    return;
  lastHeartbeatTime = millis();

  printTime();
  Serial.print("alive.  state=");
  Serial.print(stateName(state));
  Serial.print("  button pin=");
  Serial.print(digitalRead(BUTTON_PIN));
  Serial.print("  times triggered=");
  Serial.print(timesTriggered);
  Serial.print("  presses ignored=");
  Serial.print(pressesIgnored);

  // Repeated here on purpose. A reset drops the USB port, so the startup line
  // is usually gone before the monitor can be reopened; the heartbeat is what
  // you will actually get to read.
  Serial.print("  last reset=");
  Serial.println(resetReasonName(lastResetReason));
}

void setup() {
  lastResetReason = esp_reset_reason();

  if (DEBUG_SERIAL) {
    Serial.begin(115200);
    delay(1000);

    // Discard text instead of waiting when nothing is reading, so closing the
    // serial monitor cannot freeze a troubleshooting build.
    Serial.setTxTimeoutMs(0);
  }

  // HIGH before OUTPUT. The other order drives the pins LOW for an instant and
  // fires both devices on every power-up and reset.
  setTriggerOutputs(TRIGGER_IDLE);
  pinMode(AUDIO_TRIGGER_PIN, OUTPUT);
  pinMode(VIDEO_TRIGGER_PIN, OUTPUT);
  setTriggerOutputs(TRIGGER_IDLE);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Seed from the real level, or a button held down at power-up counts as a
  // fresh press.
  buttonReading = digitalRead(BUTTON_PIN);
  buttonSteady = buttonReading;

  stateStartTime = millis();

  if (DEBUG_SERIAL) {
    Serial.println();
    Serial.println("=== Need for Speed Nameplate ===");
    Serial.print("last reset: ");
    Serial.println(resetReasonName(lastResetReason));
    Serial.print("lockout ");
    Serial.print(VIDEO_TIME);
    Serial.println(" ms");
  }
}

void loop() {
  updateStateMachine();
  printHeartbeat();

  // Read the button even when the press will be ignored, so edges are thrown
  // away as they happen instead of queueing up and firing later.
  if (buttonWasJustPressed()) {
    if (state == WAITING_FOR_PRESS) {
      startPlayback();
    } else {
      pressesIgnored = pressesIgnored + 1;

      if (DEBUG_SERIAL) {
        printTime();
        Serial.print("press ignored, busy with ");
        Serial.println(stateName(state));
      }
    }
  }
}
