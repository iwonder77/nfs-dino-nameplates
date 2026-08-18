# Need for Speed - Dino Nameplates

Button-triggered audio + video interactive for the Allosaurus and
Ceratosaurus exhibits.

## Overview

A visitor presses one button on the nameplate. A short clip plays on the
BrightSign-driven monitor and an audio module speaks the dinosaur's name with the
correct pronunciation. Presses during playback are discarded rather than queued,
so a clip always plays start to finish and a visitor cannot machine-gun the
button into a stutter.

Two separate units run this firmware - Allosaurus and Ceratosaurus - but both have
similar lockouts and video playback periods, so uploading this sketch to any cabinet
will work.

## Hardware

| Item       | Part                              | Notes                                      |
| ---------- | --------------------------------- | ------------------------------------------ |
| Controller | SparkFun Pro Micro ESP32-C3       | `esp32:esp32:sparkfun_pro_micro_esp32c3`   |
| Button     | Metal anti-vandal, N.O., to GND   | Long cable run from enclosure to nameplate |
| Audio      | DY-HL30T Audio Module             | Triggered by an active-LOW pulse           |
| Video      | BrightSign player, GPIO triggered | Handles its own playback lockout           |

### Schematic

<!-- TODO: wiring diagram / schematic in docs/ and linked here. -->

### Button input protection - read this before rebuilding anything

**The button was originally wired straight from the long cable run to the GPIO
pin, and it did not work.** Pressing the button restarted the microcontroller -
what looked like a brown-out, though the reset reason always read `power on`,
never `brownout`. The failure was intermittent, and it only ever happened with
the long cable fitted: shorting the same pin to GND at the board never failed
once.

I suspected that the main culprit was the long cable run that stored charge and,
having little series impedance, allowed charge to dump into the GPIO pin when the
button was closed, which rang the pin below ground and affected reset circuitry.

**A single 1 kΩ series resistor near the board end fixed it.** Its main purpose
was to limit the inrush current to a few milliamps. However, **this is not
the final solution**. Even though it addresses the cable transient issue, it
does little to nothing for human-body ESD (which fried a Raspberry Pi + button
project). I'm working on a small ESD protection circuit specifically for GPIO
button inputs, mainly because these issues are prone to hurt us given the hundreds
of thousands of visitors we get per week.

A rough draft of the topology of this ESD protection circuit is the following:

```

                                         +3V3
                                           |
                                        [ 10k ]
                                           |
  button —————————————————+—————[ 1k ]—————+—————————— GPIO pin
  (long cable)            |                |
                         TVS            0.15uF
                          |                |
                         GND              GND
```

## Pinout

SparkFun Pro Micro ESP32-C3. Matches the constants at the top of the sketch
(`Config.h` after the migration).

| Pin | GPIO  | Direction      | Idle | Function                                          |
| --- | ----- | -------------- | ---- | ------------------------------------------------- |
| 5   | GPIO5 | `INPUT_PULLUP` | HIGH | Visitor button, closes to GND                     |
| A0  | GPIO0 | `OUTPUT`       | HIGH | Audio module trigger, active LOW, 100 ms pulse    |
| A4  | GPIO4 | `OUTPUT`       | HIGH | BrightSign GPIO trigger, active LOW, 100 ms pulse |

## Deployment & Maintenance

### Build & flash

```bash
arduino-cli compile --profile pro-micro-c3 nameplate-controller
arduino-cli upload  --profile pro-micro-c3 -p /dev/cu.usbmodemXXXX nameplate-controller
```

No external libraries. The `pro-micro-c3` profile in `sketch.yaml` pins
esp32:esp32 3.3.10, which is what makes the build reproducible. `default_port`
is deliberately not committed - it differs per machine, so pass `-p` yourself.

### Before you flash

1. **`DEBUG_SERIAL` must be `0`.** On this board `Serial.print()` waits for the
   host to accept the text, and on USB power with no serial monitor open that
   wait never ends - the sketch freezes on the first message and the button stops
   working. Set it to `1` for bench work only.
   <!-- After migration: this becomes -DDEBUG_LEVEL=0, and a release build
        contains no Serial calls at all. -->
2. **Set the lockout for this exhibit.** `VIDEO_TIME` is the entire safety net:
   too short and a visitor can restart the show part way through. Set it to
   whichever is longer, the video or the audio.
   <!-- TODO: record the real media lengths for each unit. -->
3. **Tag the flash** so the repo can answer what is running on that exhibit:
   ```bash
   git tag -a deploy/2026-08-18-allosaurus -m "flashed to allosaurus nameplate"
   git push --tags
   ```

### What working looks like

- Press → both trigger lines pulse LOW together for 100 ms → audio and video
  start together.
- Presses during playback do nothing at all, and nothing fires late afterwards -
  they are discarded, not queued.
- Roughly 6.6 s from one accepted press to the next being accepted (100 ms pulse +
  5.5 s lockout + 1 s cooldown).
- Nothing fires at power-up, at reset, or on a USB re-plug.
- On a debug build, a heartbeat line every 10 s with state, trigger count,
  ignored-press count, and the last reset reason.

### When something is wrong

| Symptom                                        | Likely cause                                                                                  | What to do                                                                                                             |
| ---------------------------------------------- | --------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------- |
| Button restarts the board                      | Cable transient injecting current into the GPIO                                               | Check the 1 kΩ series resistor is fitted **at the board end** - at the button end it does nothing. See Hardware above. |
| Exhibit is dead, button does nothing           | `DEBUG_SERIAL` left at `1` with no monitor attached - the sketch is frozen on its first print | Reflash with `DEBUG_SERIAL 0`                                                                                          |
| Phantom triggers with nobody present           | Floating input - failed external pull-up or a broken conductor                                | Confirm the pull-up and that the internal pull-up is still enabled                                                     |
| Video restarts part way through                | Lockout shorter than the media                                                                | Raise `VIDEO_TIME` to the longer of video and audio                                                                    |
| Audio fires but video does not (or vice versa) | One trigger line open, or a device-end pull-up missing                                        | Scope both lines during a press; they should go LOW together                                                           |
| Both devices fire at every power-up            | Output pins driven LOW during bring-up                                                        | The idle level must be written **before** `pinMode(OUTPUT)` and again after                                            |
| Reset reason reads `brownout`                  | The supply rail actually sagged                                                               | Look at supply capacity, wiring gauge, and amplifier load spikes - not at this firmware                                |
| Reset reason reads `power on` unexpectedly     | Reset domain disturbed by injected current - the cable-transient signature                    | Protection circuit, not the supply                                                                                     |
| Reset reason reads `panic` or a watchdog       | Firmware fault                                                                                | Look at the code, not the wiring                                                                                       |

Read the reset reason on the heartbeat, not just at startup - a reset drops the
USB port, so the startup line is usually gone before a monitor can be reopened.

### Quirks worth knowing

- The BrightSign manages its own video lockout: once a clip starts, it ignores
  further triggers until playback ends. Redundant video triggers are harmless.
- Neither device reports back to the controller, so the lockout is nothing but a
  timer. There is no feedback path to make it smarter.
- Diagnose physically, not theoretically: short at the board, then at the far end
  of the cable, then press with an insulating tool, then move the whole assembly
  to a bench. Run a control test — leave it powered and untouched for as long as
  the test takes and confirm it does not reset on its own.

## Architecture

<!-- TODO: after the class split (STYLE-MIGRATION-PLAN.md Tier 3), one short
     paragraph per class: App, ButtonInput, TriggerOutput, Config, Debug. -->

Currently a single-file sketch. A four-state machine -
`WAITING_FOR_PRESS → SENDING_PULSE → PLAYING → COOLING_DOWN` - runs
non-blocking in `loop()`, with a 25 ms debounce on the button and a 100 ms pulse
on both trigger outputs. The button is read on every pass even while a press
would be ignored, so edges are discarded as they happen instead of queueing up
and firing later.
