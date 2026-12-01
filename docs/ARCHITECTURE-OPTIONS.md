# Architecture Options: Button-Triggered A/V Exhibit

Design review and alternatives for the Allosaurus Nameplate interactive.
Companion document: `HARDWARE-PROTECTION.md`.

---

## 1. Requirements

### What the exhibit does

A visitor presses one button. A dinosaur animation plays on a display, and a
short audio clip speaks the dinosaur's name correctly.

### The media

| | Length | Behaviour |
|---|---|---|
| **Video** | ~20 s | Dinosaur animation. Plays once per showing. |
| **Audio** | ~2–3 s | Correct pronunciation of the name. **Repeatable.** |

**The audio and video are deliberately independent.** They are not two halves of
one clip, and combining them into a single media file is explicitly not
acceptable — a guest who did not catch the pronunciation must be able to hear it
again without sitting through the whole animation.

### Behavioural requirements

1. A press starts both the animation and the pronunciation.
2. A guest may repeat the pronunciation after the audio finishes plus a short
   cooldown — **5.5 s total** (2–3 s audio + margin).
3. Presses inside that 5.5 s window are discarded, not queued.
4. Presses during the animation replay the pronunciation but **do not** restart
   the animation.
5. No spurious trigger at power-up or reset.

### Division of responsibility — important

**The BrightSign manages the video lockout itself.** Once an animation starts, it
ignores further triggers until playback ends. That behaviour is native to the
player and requires nothing from the controller.

This collapses what initially looks like a two-timer problem into a one-timer
problem. The controller needs **a single 5.5 s lockout**, applied to both
outputs. Redundant video triggers are simply discarded by the player.

That is worth stating plainly because it changes which architectures are viable.
Two independent lockouts would rule out most of the simple hardware options
below. One lockout does not.

### Environmental requirements

Hundreds of visitors daily, arriving over carpet. Children will operate the
button as hard and as fast as they physically can. See `HARDWARE-PROTECTION.md`
for the electrical consequences — every architecture here needs that protection
circuit, and none of them substitute for it.

---

## 2. The question to answer before choosing

**Are the audio module and BrightSign trigger inputs edge-triggered or
level-sensitive?**

This single fact determines whether the simple hardware options are elegant or
awkward, and it is worth ten minutes with a bench supply to establish.

- **Edge-triggered** (fires on the HIGH→LOW transition, ignores how long the line
  stays low): one timer does both jobs. Its leading edge triggers the device; its
  sustained output *is* the lockout. Every no-code option below becomes a single
  component.
- **Level-sensitive** (repeats or holds while the line is low): the trigger pulse
  and the lockout must be separate signals, roughly doubling the timing hardware.

The as-built firmware sidesteps this by emitting a deliberate 100 ms pulse and
tracking the lockout separately in software — which is exactly the flexibility a
microcontroller buys you.

---

## 3. Architecture options

### A. Microcontroller — as built

**ESP32-C3 running a four-state machine.** Debounces the button, emits a 100 ms
active-LOW pulse on two pins simultaneously, enforces a 5.5 s lockout, and
guarantees idle-HIGH outputs from power-up.

**Strengths**

- Pulse width and lockout are independent and exact. Neither depends on RC
  tolerance, temperature, or component ageing.
- Changing timing is editing a constant.
- Extensible. Adding a status LED, a second trigger, a visit counter, or a
  hardware-fault output is a few lines rather than a redesign.
- **Diagnostics.** This is the underrated one. During commissioning, the
  state-transition log and `esp_reset_reason()` turned "it resets sometimes" into
  a solved root cause. No other option here can tell you *why* it failed.

**Weaknesses**

- Firmware is a maintenance liability. Changing the lockout needs a laptop,
  arduino-cli, the ESP32 core, and someone who knows all three.
- Non-isolated outputs. Direct GPIO-to-GPIO across independent supplies is what
  made grounding load-bearing in this build.
- Single point of failure with no health indication. If it hangs, the exhibit is
  silently dead.
- Platform-specific traps: strapping pins, USB CDC blocking writes when no host
  reads. Both bit this project and both are now documented in the sketch.

**Verdict:** justified, and the diagnostics genuinely earned their cost during
bring-up. Carrying that complexity permanently for a benefit consumed once is the
honest trade-off.

---

### B. Single monostable IC — the discrete answer

**A CD4538 dual precision monostable, or a 555/556.**

A non-retriggerable monostable ignores trigger inputs while its output is active.
That *is* the machine-gun protection — it is the part's defined behaviour, not
something you design.

**If the trigger inputs are edge-triggered:** one monostable, period 5.5 s. Its
falling edge triggers both devices; its 5.5 s output blocks retriggering. One IC,
a handful of passives, done.

**If they are level-sensitive:** two monostables (one CD4538 package).

- **MS1**: 100 ms, triggered by the button. Its output is the device pulse — and
  because it ignores retriggers during its cycle, *this stage also debounces the
  button*. 100 ms swamps a few milliseconds of contact bounce for free.
- **MS2**: 5.5 s, triggered by MS1's edge, its output gating MS1's trigger input
  through a transistor or diode.

**Strengths**

- No firmware, no toolchain, nothing to reflash.
- Cheap and physically small.
- The debounce comes free with the pulse generation.
- Failure modes are visible with a meter.

**Weaknesses**

- **Timing stability.** A 5.5 s period needs a large RC, which means an
  electrolytic at ±20 % tolerance that drifts with temperature and age. Expect
  4.5–7 s over the exhibit's life. Use film or tantalum for ±10 %.
- No diagnostics whatsoever.
- Changing the lockout means swapping a resistor, which is fine, but requires
  someone comfortable opening the enclosure with a soldering iron.

Use a CMOS part (CD4538, TLC555, LMC555) so high-value timing resistors work at
low current and the supply range is flexible.

**Verdict:** the right answer if you want no software in the exhibit and can
accept ±20 % on the lockout. For "ignore presses for about five seconds," that
tolerance is irrelevant.

---

### C. Industrial one-shot timing relay

**A DIN-rail single-shot timer** — Omron H3DK, Crouzet, Macromatic and similar
all offer this function. Button in, relay contact out, dial-set period, and the
one-shot function inherently discards retriggers during its cycle.

Three properties matter for a permanent public installation:

- **The dry contact output is galvanically isolated.** The entire ground-reference
  problem documented in `HARDWARE-PROTECTION.md` largely disappears, and a dry
  contact is exactly what these trigger inputs are designed to see.
- **Timing adjusts with a screwdriver.** No laptop, no toolchain, no firmware.
- **Facilities staff can already service it.** It looks like the rest of the
  building's controls, and a spare is a stock item rather than a programmed board.

**Weaknesses**

- $30–80 versus roughly $10 of parts.
- Physically larger; needs DIN rail or a bracket.
- Audible click on every operation. In a quiet gallery, inside a nameplate
  enclosure, that may or may not matter.
- The same edge-versus-level question applies: if the inputs are level-sensitive,
  you need a second relay for the pulse, doubling cost and size.
- A dial can be knocked or drift; it is adjustable both by intent and by accident.

**Verdict:** strongest option for a ten-year unattended install where isolation
and screwdriver-adjustable timing outweigh precision you do not need.

---

### D. BrightSign-native

**Let the media player do all of it.** The BrightSign is already a computer with
GPIO, a state machine, and a scheduler — and it already manages its own video
lockout.

- Button → BrightSign GPIO input.
- Presentation logic plays the animation and pulses a **GPIO output** to trigger
  the audio module.
- The 5.5 s audio lockout lives in the presentation's state machine.

**Strengths**

- Deletes an entire subsystem: no controller board, no 5 V supply, no second
  enclosure, no firmware repository.
- Zero added hardware cost.
- One less device to fail, power, and document.

**Weaknesses**

- Moves the logic into BrightAuthor, where a 5.5 s inhibit is achievable but
  fiddlier than five lines of C, and harder to review.
- Ties exhibit behaviour to a specific player model's GPIO capabilities and
  firmware. Verify the output can sink enough current to pull the audio module's
  trigger low.
- Debounce quality depends on the player's input conditioning, which is not
  specified for a long cable run. The external RC and series resistor still apply.
- If the player is ever swapped or repurposed, the interactive logic goes with it.

> **Note:** an earlier review suggested feeding the player's audio output to the
> amplifier and deleting the audio module entirely. **That is ruled out by the
> requirements.** The pronunciation must be repeatable independently of the
> animation, which a single combined media file cannot do.

**Verdict:** the lowest-part-count option and worth serious consideration, but it
trades a small, reviewable C file for presentation-tool configuration.

---

### E. Discrete Schmitt logic (74HC14)

RC into a Schmitt inverter debounces; a differentiator generates the pulse; a
third stage plus diodes forms the inhibit.

Achievable, and instructive, but it uses more parts than option B for the same
result, and the long-period one-shot is the awkward part. Choose it only if a
monostable IC is unavailable.

---

### F. Purely passive — not possible

Worth stating explicitly, because it gets proposed.

A 5.5 s lockout requires **stored state**. The only passive way to store it is an
RC, which must then *gate* something — and gating requires an active device.
Thermal delay relays and capacitor-slugged relay coils exist, but deliver tens to
hundreds of milliseconds with poor repeatability, not a stable multi-second
lockout.

Anyone proposing "just an RC and a relay" has not worked out the numbers.

---

## 4. Comparison

| | Parts | Timing accuracy | Adjust by | Isolated | Serviceable by | Diagnostics |
|---|---|---|---|---|---|---|
| **A. Microcontroller** | ~15 | Crystal | Reflash | No | Specialist | Excellent |
| **B. Monostable IC** | ~12 | ±10–20 % | Swap resistor | No | Technician + iron | None |
| **C. Timing relay** | 1 module | ±5–10 % | Screwdriver | **Yes** | Facilities staff | None |
| **D. BrightSign** | 0 added | Software | BrightAuthor | Player input | AV staff | Player logs |
| **E. Discrete logic** | ~20 | ±20 % | Swap resistor | No | Technician + iron | None |

---

## 5. Recommendation

**For this exhibit, as built: keep the microcontroller.** It works, it is now
well-characterised, its failure modes have been found and fixed in the field, and
the requirements are met without further change. Replacing a working, debugged
system to save $10 of parts is not an engineering improvement.

**Two additions before final sign-off:**

1. **A status LED on the enclosure**, driven from the state machine. Floor staff
   can then distinguish "button dead" from "audio dead" without a laptop. This is
   the largest remaining operational gap — the exhibit currently has no way to
   report its own health, since the serial heartbeat only exists in a debug build
   that must not be deployed.
2. **Optocouplers on both trigger outputs.** This removes the ground topology from
   the list of things that must stay correct forever, and retrofits the main
   advantage of the relay option onto the existing design.

**For the next exhibit of this type**, specify the timing relay or the monostable
IC unless the requirements genuinely need programmable behaviour. The
microcontroller's decisive advantage here was diagnostic, and diagnostics are a
commissioning tool, not an operational one.

---

## 6. Cross-cutting design notes

These apply regardless of architecture.

### Fail-safe at power-up

Both trigger lines must be **idle-HIGH before anything drives them**, including
during the few hundred milliseconds of bootloader time before firmware runs. The
device-side pull-ups cover that window. In firmware, set the output level *before*
switching the pin to an output — the reverse order drives the line LOW for an
instant and fires both devices on every reset.

### Discard presses, never queue them

A press arriving during the lockout must be thrown away as it happens. Queueing
produces the exact machine-gun behaviour the lockout exists to prevent, just
delayed. In the as-built firmware this is why the debouncer runs on every loop
iteration even when the press will be ignored.

### Timing drift and which direction to err

Set the lockout **longer** than the audio, never shorter. An RC-based design at
±20 % should be dialled to a nominal value whose lower bound still exceeds the
clip length. A lockout that drifts short lets a press cut off the pronunciation
mid-word, which is worse than a slightly long wait.

### Naming timing constants honestly

The as-built firmware names its lockout `VIDEO_TIME`, which is now misleading: the
video is ~20 s and this constant is the **audio repeat lockout** at 5.5 s. Whoever
opens this file next will misread it. Name constants for what they control, not
for what they were originally derived from.

### Status indication is not optional

Every option above except D fails silently. An LED on the enclosure costs one GPIO
and one resistor and converts a silent failure into a visible one. Specify it at
design time.

### Input protection is not architecture-dependent

Nothing in this document substitutes for the series resistor, clamp, and grounding
practice in `HARDWARE-PROTECTION.md`. A timing relay on the end of an unprotected
long cable fails as surely as a microcontroller does — differently, and more
expensively.

---

## 7. Revision history of this review

An earlier verbal review suggested the strongest simplification was to combine
audio and video into one media file and let the BrightSign play both, deleting the
audio module and the microcontroller together.

**That recommendation is withdrawn.** The requirement that the pronunciation be
independently repeatable makes a combined media file unusable. The two-device
architecture is correct, and the audio module is not redundant.

The clarification that the BrightSign self-manages its video lockout also removed
the need for two independent timers in the controller, which restored the simple
hardware options (B and C) to viability. Both conclusions changed on facts that
only emerged from asking — a reminder that a design review is only as good as its
requirements.
