# Need for Speed - Dino Nameplates

## Overview

Button-triggered audio + video firmware for the Allosaurus and Ceratosaurus
interactives. A visitor presses one button next to the nameplate. A short clip plays on the
monitor (driven by a BrightSign) and an audio module outputs an mp3 file that correctly
pronunciates the dinosaur's name. Additional presses during playback are discarded rather
than queued, so a clip always plays start to finish and a visitor cannot machine-gun the
button into stuttering or continuously replaying the audio.

Two separate cabinet installs on the floor run this firmware - the Allosaurus and the
Ceratosaurus - but because both have similar audio and video playback periods, uploading
this sketch to any cabinet will work.

## Hardware

| Item       | Part                               | Notes                                          |
| ---------- | ---------------------------------- | ---------------------------------------------- |
| Controller | SparkFun's ESP32-C3 Pro Micro      | fqbn: `esp32:esp32:sparkfun_pro_micro_esp32c3` |
| Button     | Arcade button, N.O., pulled to GND | Long cable run from enclosure to nameplate     |
| Audio      | DY-HL30T Audio Module              | Triggered by an active-LOW pulse               |
| Video      | BrightSign player, GPIO triggered  | Handles its own playback lockout               |

### Schematic

<!-- TODO: wiring diagram / schematic in docs/ and linked here. -->

## Pinout

SparkFun Pro Micro ESP32-C3. Matches the constants at the top of the sketch
(`Config.h` after the migration).

| Pin | GPIO  | Direction      | Idle | Function                                          |
| --- | ----- | -------------- | ---- | ------------------------------------------------- |
| 5   | GPIO5 | `INPUT_PULLUP` | HIGH | Visitor button, closes to GND                     |
| A0  | GPIO0 | `OUTPUT`       | HIGH | Audio module trigger, active LOW, 100 ms pulse    |
| A4  | GPIO4 | `OUTPUT`       | HIGH | BrightSign GPIO trigger, active LOW, 100 ms pulse |

## Deployment & Maintenance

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

### What working looks like

- Button press → both trigger lines pulse LOW together for 100 ms → audio and video
  start together.
- Presses during playback do nothing during the first 5-6 seconds, after this lockout
  period the sound module may fire off the name on the next accepted button press, the
  BrightSign handles its own video playback lockout
- Nothing fires at power-up, at reset, or on a USB re-plug.
- On a debug build, a heartbeat line every 10 s with state, trigger count,
  ignored-press count, and the last reset reason.

### Quirks worth knowing

- The BrightSign manages its own video lockout: once a clip starts, it ignores
  further triggers until playback ends.
- Neither device reports back to the controller, so the lockout is nothing but a
  timer. There is no feedback path to make it smarter.

## Architecture

<!-- TODO: after the class split (STYLE-MIGRATION-PLAN.md Tier 3), one short
     paragraph per class: App, ButtonInput, TriggerOutput, Config, Debug. -->
