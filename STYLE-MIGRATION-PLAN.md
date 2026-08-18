# Style Guide Migration Plan

Bringing `nfs-dino-nameplate.ino` into line with the [C++/Firmware Style
Guide](https://thanksgiving-point.github.io/styleguide.html) v2.0 (2026-07-31).

Companion documents: `ARCHITECTURE-OPTIONS.md`, `HARDWARE-PROTECTION.md`.

---

## 0. Read this first

The guide opens with a caveat that applies directly here:

> It applies to new code and to files you're already editing. Don't retrofit a
> working exhibit just to match it.

So the work below is split into three tiers. Each tier is independently
shippable and leaves the sketch compiling and flashable.

| Tier | Scope | Risk | Do it if |
|---|---|---|---|
| **1 - Repo & mechanical** | git init, `.clang-format`, `.clangd`, `.gitignore`, layout, `sketch.yaml` pinning, README | none - no code semantics change | always. Nothing here can break the exhibit. |
| **2 - Naming, Config.h, Debug.h** | `config::` constants with units, `enum class` state, `stdint` widths, `Debug.h` macros | low - all local, compiler-checked | the sketch is going to be touched again for any reason |
| **3 - Class split + watchdog** | `src/` classes (`App`, `ButtonInput`, `TriggerOutput`), task watchdog | moderate - real restructure, needs bench re-verification | the behaviour in `ARCHITECTURE-OPTIONS.md` §1 is still going to change, or this becomes the template for the next nameplate |

**Recommendation:** do Tier 1 and Tier 2 now, and Tier 3 at the same time as the
next behavioural change rather than as a standalone refactor. Tier 3's one piece
worth pulling forward regardless is the **watchdog (§4.2)** - it is the only
guide violation that has a field failure mode, and it is ~10 lines.

What the sketch already gets right, so nobody "fixes" it: rollover-safe
subtraction throughout (§6.1), no dynamic allocation or `String` (§6), no
blocking calls in `loop()` (§4.1), no ISRs to audit (§6.2), and comments that
explain *why* rather than *what* (§8.3). The working copy is also outside any
cloud-sync folder (§9.3) - `~/Documents` here is local, not iCloud-backed.

---

## 1. Tier 1 - Repository and mechanical conformance

### 1.1 Target layout (§1.1)

Today everything sits in one flat folder that is simultaneously the repo root
and the sketch folder, with two design docs beside the `.ino`:

```
nfs-dino-nameplate/
├── nfs-dino-nameplate.ino
├── sketch.yaml
├── ARCHITECTURE-OPTIONS.md
└── HARDWARE-PROTECTION.md
```

Target:

```
nfs-dino-nameplate/                 # repo root, one repo per exhibit interactive
├── .clang-format                   # BasedOnStyle: LLVM   (§2.1)
├── .clangd                         # copy verbatim from allosaurus-footprint-interactive
├── .gitignore                      # **/build
├── README.md                       # §8.4
├── docs/
│   ├── ARCHITECTURE-OPTIONS.md
│   ├── HARDWARE-PROTECTION.md
│   └── (schematic / wiring diagram / photos)
└── nameplate-controller/           # a sketch, named by ROLE not chip (§1.1)
    ├── nameplate-controller.ino
    ├── sketch.yaml
    └── src/                        # Tier 3
```

Two notes on the rename:

- The sketch folder and `.ino` must share a name (`arduino-cli` requires it), so
  both change together. `nfs-dino-nameplate` names the *exhibit*, which is the
  repo's job; the sketch inside it gets a role name. `nameplate-controller` is
  the proposal - substitute whatever reads best.
- There is exactly one board here, so a single sketch folder. Should the audio
  module ever get its own MCU, it becomes a sibling folder, not a subfolder.

### 1.2 Files to add

`.clang-format` - the whole file:

```yaml
BasedOnStyle: LLVM
```

`.gitignore`:

```
**/build
```

`.clangd` - copy verbatim from
`Allosaurus Footprint Interactive/allosaurus-footprint-interactive/.clangd`.
Editor support only; it does not affect the build.

`src/Debug.h` (Tier 2) - copy **verbatim** from the guide §7 / from
`piston-interactive/piston-dynamics/src/Debug.h`. Do not edit it; if it needs to
change, it changes everywhere.

### 1.3 `sketch.yaml` (§9.3)

Current:

```yaml
default_fqbn: esp32:esp32:sparkfun_pro_micro_esp32c3
default_port: /dev/cu.usbmodem113101
```

The FQBN is right; the file is what makes a build reproducible, so it needs
pinned platforms. `default_port` differs per machine - keep it locally, don't
commit the churn.

```yaml
default_fqbn: esp32:esp32:sparkfun_pro_micro_esp32c3
platforms:
  - platform: esp32:esp32 (3.3.10)
```

3.3.10 is what is installed on this machine today (3.3.11 is available). No
external libraries are used, so no `libraries:` block. Pin the version actually
tested on the bench, not the newest - and note that the watchdog API in §3.6
below assumes core 3.x.

### 1.4 Formatting (§2.1)

`clang-format` decides, nothing else. The current file is Arduino-IDE
formatted, which is close to LLVM but will still reflow - notably the blank
lines between the `else if` arms of `updateStateMachine()` and a few comment
blocks that run past 80 columns.

```bash
clang-format -i nameplate-controller/nameplate-controller.ino
```

Do this as its own `style:` commit (§9.1) *before* any restructuring, so the
mechanical reflow never mixes with a real change in a diff. `clang-format`
20.1.8 is already on this machine.

### 1.5 README (§8.4)

The highest-value document in the repo, and it does not exist yet. Required
sections, with the source material already written:

- **Overview** - visitor's point of view. Source: `ARCHITECTURE-OPTIONS.md` §1.
- **Hardware** - Pro Micro ESP32-C3, the audio module, the BrightSign, the
  button, plus the protection circuit from `HARDWARE-PROTECTION.md`. Links and
  a wiring diagram (the diagram is a gap - `docs/` has no schematic yet).
- **Pinout** - a table matching `Config.h`. This is where the strapping-pin
  reasoning currently living in the `.ino` header belongs, because it explains
  why the pinout cannot be casually rearranged.
- **Deployment & Maintenance** - `arduino-cli` invocation, the `DEBUG_LEVEL`
  build flag, which unit gets which variant (§5.2 / §3.4 below), and failure
  symptoms → causes → recovery. Written for a technician who has never seen the
  code. Source: the reset-reason table, `HARDWARE-PROTECTION.md`, and the
  "video restarts part way through" failure mode.
- **Architecture** - after Tier 3 only: one short paragraph per class.

Model it on `piston-interactive/README.md`, which already has this shape
including the "What working looks like" / "When something is wrong" /
"Quirks worth knowing" subsections.

### 1.6 Git (§9)

The directory is not a git repository at all today, so §9.2's question - "what
is running on that exhibit?" - currently has no answer.

```bash
git init
git config --global user.email you@thanksgivingpoint.org   # one-time
git config --global pull.rebase true                       # one-time
```

Then commit in the order given in §5 below, and tag at the moment of flashing:

```bash
git tag -a deploy/2026-08-18-allosaurus -m "flashed to allosaurus nameplate"
git push --tags
```

---

## 2. Tier 2 - Naming, `Config.h`, `Debug.h`

### 2.1 Constants → `config::` with units (§2.3, §5)

Every tunable moves into `namespace config` in `src/Config.h` as `constexpr`,
grouped under `// ----- SECTION -----` banners, with units in the name.

| Today | Target | Why |
|---|---|---|
| `const unsigned long VIDEO_TIME = 5500` | `constexpr uint32_t REPEAT_LOCKOUT_MS` | units; and see §3.4 - the name is currently wrong, not just unit-less |
| `const int DEBUG_SERIAL = 0` | `DEBUG_LEVEL` build flag (§2.4) | guide §7 mechanism |
| `const int BUTTON_PIN = 5` | `constexpr uint8_t BUTTON_PIN` | width (§6) |
| `const int AUDIO_TRIGGER_PIN = A0` | `constexpr uint8_t AUDIO_TRIGGER_PIN` | width |
| `const int VIDEO_TRIGGER_PIN = A4` | `constexpr uint8_t VIDEO_TRIGGER_PIN` | width |
| `const int TRIGGER_IDLE = HIGH` | `constexpr uint8_t TRIGGER_IDLE_LEVEL` | width; `_LEVEL` reads as a logic level, not a duration |
| `const int TRIGGER_ACTIVE = LOW` | `constexpr uint8_t TRIGGER_ACTIVE_LEVEL` | as above |
| `const unsigned long DEBOUNCE_TIME = 25` | `constexpr uint32_t BUTTON_DEBOUNCE_MS` | units |
| `const unsigned long PULSE_TIME = 100` | `constexpr uint32_t TRIGGER_PULSE_MS` | units |
| `const unsigned long COOLDOWN_TIME = 1000` | `constexpr uint32_t COOLDOWN_MS` | units |
| `const unsigned long HEARTBEAT_TIME = 10000` | `constexpr uint32_t HEARTBEAT_MS` | units |
| `Serial.begin(115200)` | `constexpr uint32_t SERIAL_BAUD` | no magic numbers in logic (§5) |
| `delay(1000)` | `constexpr uint32_t SERIAL_SETTLE_MS` | as above |
| — | `constexpr uint32_t WDT_TIMEOUT_MS = 5000` | new, §3.6 |

**Derived constant (§5.1).** The `.ino` currently explains in a comment that the
real lockout is `VIDEO_TIME` plus the 100 ms pulse. An explanation in a comment
is not searchable; give it a name and use it in the boot banner and the ignored-
press log:

```cpp
// The pulse ends before the lockout clock starts, so the wall-clock gap between
// two accepted presses is the sum of all three. Erring long is the safe
// direction (see ARCHITECTURE-OPTIONS.md §1).
constexpr uint32_t TOTAL_LOCKOUT_MS =
    TRIGGER_PULSE_MS + REPEAT_LOCKOUT_MS + COOLDOWN_MS;
```

### 2.2 The state constants → `enum class` (§2.2)

```cpp
enum class AppState : uint8_t {
  WAITING_FOR_PRESS,
  SENDING_PULSE,
  PLAYING,
  COOLING_DOWN,
};
```

Four `const int`s plus an `int state` become one type the compiler can check.
`stateName()` becomes `appStateName(AppState)` as a `static inline` next to the
enum - same pattern as `config::pistonSizeName()` in `piston-dynamics`. The
`if`-chain can stay a `switch` with no `default:`, so adding a state produces a
warning at every site that needs updating.

### 2.3 Identifier renames (§2.2)

Locals and parameters are `snake_case`; functions stay `camelCase` (already
correct throughout); members take a trailing underscore.

| Today (local / param) | Target |
|---|---|
| `whichState` | `which_state` |
| `nowReading` | `now_reading` |
| `newState` | `new_state` |
| `timeInState` | `time_in_state` |

| Today (file-scope global) | Target (member, Tier 3 owner) |
|---|---|
| `state` | `state_` — `App` |
| `stateStartTime` | `state_start_ms_` — `App` |
| `buttonReading` | `reading_` — `ButtonInput` |
| `buttonSteady` | `steady_` — `ButtonInput` |
| `buttonChangeTime` | `change_ms_` — `ButtonInput` |
| `timesTriggered` | `times_triggered_` — `App` |
| `pressesIgnored` | `presses_ignored_` — `App` |
| `lastHeartbeatTime` | `last_heartbeat_ms_` — `App` |
| `lastResetReason` | `last_reset_reason_` — `App` |

In Tier 2 (before the class split) these stay file-scope and take no trailing
underscore - the underscore means *member*, and applying it early is misleading.
Rename them once, in Tier 3, when they actually become members.

### 2.4 Integer widths (§6)

`int` and `unsigned long` are out: their widths vary by platform. `uint8_t` for
pins and levels, `uint32_t` for every timestamp, duration, and counter,
`size_t` for sizes. Note that `Serial.printf("%lu")` expects `unsigned long`, so
cast at the format site (`(unsigned long)value`) exactly as the Allosaurus
sketch does - `uint32_t` is `unsigned int` on the C3 and mismatches the
specifier.

### 2.5 Debug logging (§7)

The current `if (DEBUG_SERIAL)` blocks are a good instinct that the guide
implements differently and better: with `DEBUG_LEVEL 0` the macros expand to
nothing, so a release build contains no `Serial` calls at all. That eliminates
the freeze hazard documented in the `.ino` header more thoroughly than the
runtime guard does, because there is no `Serial.begin()` either.

- Copy `Debug.h` verbatim into `src/`. Do not extend it.
- Every `Serial.print*` becomes `DEBUG_PRINT` / `DEBUG_PRINTLN` /
  `DEBUG_PRINTF`. Bare `Serial` calls disappear from all code, `.ino` included.
- `printTime()` goes away. Its job folds into the format string, which also
  collapses the 6-call print chains into one line:

  ```cpp
  DEBUG_PRINTF("[%lu] %s -> %s after %lu ms\n", (unsigned long)now_ms,
               appStateName(state_), appStateName(new_state),
               (unsigned long)(now_ms - state_start_ms_));
  ```

- Serial bring-up in `setup()` is wrapped in `#if DEBUG_LEVEL >= 1`, and keeps
  `Serial.setTxTimeoutMs(0)` with its existing comment - that line is why a
  debug build survives having the monitor closed.
- Set the level from the build so no source edit is needed to ship a release:

  ```bash
  arduino-cli compile --build-property "compiler.cpp.extra_flags=-DDEBUG_LEVEL=0"
  ```

  Document that command in the README's Deployment section. Keep the default of
  `1` from `Debug.h` untouched.

---

## 3. Tier 3 - Class split, watchdog, documentation

### 3.1 Why split at all (§1.2)

The `.ino` currently holds the entire program: a four-state machine, a
debouncer, two output pins, reset-reason decoding, and a heartbeat. The guide
wants real logic in `src/` classes with the `.ino` doing bring-up only, and it
wants an `App` class when a sketch "runs a state machine spanning" two or more
stateful subsystems - which is precisely what this does (button + trigger pair).

### 3.2 Target files

```
nameplate-controller/
├── nameplate-controller.ino    # banner, includes, Serial + WDT bring-up, app.setup() / app.loopOnce()
└── src/
    ├── Config.h                # all constants, the per-installation switch
    ├── Debug.h                 # verbatim
    ├── ButtonInput.h / .cpp    # owns BUTTON_PIN, debounce, one-shot press event
    ├── TriggerOutput.h / .cpp  # owns both trigger pins, boot-safe idle, non-blocking pulse
    └── App.h / .cpp            # AppState machine, counters, heartbeat
```

Each of `ButtonInput` and `TriggerOutput` touches GPIO, so both are split
`.h`/`.cpp` rather than header-only (§3.1) - the same call the house
`MatInput.h`/`.cpp` makes. All three classes own hardware or coordinate it, so
all three delete copy construction and assignment (§3.3):

```cpp
ButtonInput(const ButtonInput &) = delete;
ButtonInput &operator=(const ButtonInput &) = delete;
```

`resetReasonName()` has exactly one caller, so it becomes a file-static helper
in `App.cpp` with a one-line `//` comment (§8.2 - private helpers don't need a
Doxygen block). It is not general enough to earn a slot in `util::`.

### 3.3 Function → method map

| Today | Target |
|---|---|
| `printTime()` | deleted, folded into `DEBUG_PRINTF` format strings |
| `stateName()` | `appStateName(AppState)`, `static inline` beside the enum in `App.h` |
| `resetReasonName()` | file-static in `App.cpp` |
| `changeState()` | `App::changeState(AppState next, uint32_t now_ms)` — private |
| `buttonWasJustPressed()` | `ButtonInput::wasJustPressed(uint32_t now_ms)` — public |
| `setTriggerOutputs()` | `TriggerOutput::setBoth(uint8_t level)` — private |
| — | `TriggerOutput::fire(uint32_t now_ms)` / `update(uint32_t now_ms)` / `busy() const` — public |
| `startPlayback()` | `App::startPlayback(uint32_t now_ms)` — private |
| `updateStateMachine()` | `App::advance(uint32_t now_ms)` — private, called by `loopOnce()` |
| `printHeartbeat()` | `App::logHeartbeat(uint32_t now_ms)` — private |

**Who owns the pulse timing.** `TriggerOutput` does: `fire()` drives both lines
active and stamps the time, `update()` releases them once `TRIGGER_PULSE_MS` has
elapsed, `busy()` reports whether a pulse is still in flight. `App` keeps its
`SENDING_PULSE` state and leaves it when `!triggers_.busy()`. One owner per
piece of timing, and the observable behaviour - lockout clock starting where the
pulse ends - is unchanged.

### 3.4 The per-installation switch (§5.2)

Lines 28-42 of the `.ino` are a commented-out `#define EXHIBIT` / `#error`
block sitting above a live `VIDEO_TIME`. The pattern is right, the state is not:
the intended single switch is disabled, the real value is separate from it, and
both branches of the dead code hold the same number (6000).

Target - one loud switch at the top of `Config.h`, `constexpr` rather than
macro:

```cpp
enum class Exhibit : uint8_t { ALLOSAURUS, CERATOSAURUS };

// ===== SET PER INSTALLATION - see README "Deployment & Maintenance" =====
constexpr Exhibit INSTALLATION = Exhibit::ALLOSAURUS;
```

with a `static inline` name function for the boot banner and a `constexpr`
lookup for the lockout, so a new exhibit is one line in one place. Tag each
flash with its variant (§9.2).

**Decide first, though: do the two exhibits actually differ?** The dead code
says 6000 for both and the live constant is 5500. If they are the same number,
§5.2 does not apply - delete the switch entirely and keep one constant. A
variant mechanism that distinguishes nothing is worse than no mechanism.

**Two naming/semantics problems worth settling in the same pass.** These are
correctness questions the style pass surfaces, not style questions:

1. `ARCHITECTURE-OPTIONS.md` §1 puts the video at ~20 s and the audio at 2-3 s,
   and describes the timer as the *audio repeat* lockout - the BrightSign
   handles its own video lockout natively. The sketch's comment says "real video
   length is 5s". One of the two is stale. Whichever is right, the constant is
   not a video length, which is why the rename above is `REPEAT_LOCKOUT_MS`
   rather than `VIDEO_LENGTH_MS`: locking in `VIDEO_*` would cement the wrong
   mental model in a name that outlives the comment.
2. `ARCHITECTURE-OPTIONS.md` §1 requirement 2 asks for a **5.5 s total**
   lockout. The sketch delivers 5.5 s + 100 ms pulse + 1 s cooldown ≈ 6.6 s.
   Erring long is defensible, but the doc and the firmware should agree on the
   number.

### 3.5 `init()` and the honest bool (§4)

The guide requires hardware bring-up in an `init()` returning `bool`, with
callers checking. For pin-only classes there is nothing that can fail, so
`init()` returning an unconditional `true` would be theatre. Two things make it
real instead:

- Keep the `bool` signature and the caller-side check, so the shape is right
  when the class grows a peripheral that *can* fail, and log through
  `DEBUG_PRINTLN` on `false`.
- Move the strapping-pin constraint - the most valuable paragraph in the current
  file header - from a comment the compiler cannot read into one it can:

  ```cpp
  // GPIO2, GPIO8 and GPIO9 are sampled at reset on the C3. Nothing that idles
  // or pulses LOW may live there; GPIO2 in particular must be HIGH at reset or
  // the chip will not boot. See README "Pinout".
  static_assert(config::AUDIO_TRIGGER_PIN != 2 && config::AUDIO_TRIGGER_PIN != 8 &&
                    config::AUDIO_TRIGGER_PIN != 9,
                "audio trigger is on an ESP32-C3 strapping pin");
  ```

  Same assertion for the video trigger. A future pin change then fails at
  compile time instead of at the exhibit.

`TriggerOutput::init()` must preserve the ordering the current `setup()` gets
right and comments loudly: **write the idle level before `pinMode(OUTPUT)`, and
again after.** The other order drives both lines LOW for an instant and fires
audio and video on every power-up and reset. That comment moves with the code.
Likewise `ButtonInput::init()` keeps seeding `reading_`/`steady_` from a real
`digitalRead()`, or a button held down at power-up reads as a fresh press.

There is no recovery state to add (§4.1). A button and two output pins have no
failure mode to retry, and the loop already never blocks. Inventing an
`ERROR_RECOVERY` state here would add a branch nothing can enter.

### 3.6 Watchdog (§4.2) - the one real gap

This is the only requirement in the guide that the sketch violates with a field
consequence, and the reason it belongs in this repo is already written into it:
the code decodes `ESP_RST_TASK_WDT` and `ESP_RST_INT_WDT` in
`resetReasonName()`, but nothing ever subscribes the loop task, so those reasons
can never be reported.

Add to `setup()`, after `app.setup()`, on esp32 core 3.x:

```cpp
esp_task_wdt_config_t wdt_config = {
    .timeout_ms = config::WDT_TIMEOUT_MS,
    .idle_core_mask = 0,      // watch our task, not the idle tasks
    .trigger_panic = true,
};
if (esp_task_wdt_reconfigure(&wdt_config) != ESP_OK) {
  DEBUG_PRINTLN("WDT reconfigure failed");
}
if (esp_task_wdt_add(NULL) != ESP_OK) {   // NULL = the running (loop) task
  DEBUG_PRINTLN("WDT subscribe failed");
}
```

and one `esp_task_wdt_reset()` at the top of `loop()` - from the main loop only,
never a timer or ISR, because the point is proving the loop still turns.
Follow `piston-dynamics.ino`, which uses `reconfigure` (the core already starts
the TWDT but does not subscribe the Arduino loop task). No I2C bus here, so no
`Wire.setTimeOut()` to add.

Counters get saturation while we are in the neighbourhood (§4):

```cpp
if (times_triggered_ < UINT32_MAX) ++times_triggered_;
```

### 3.7 Timing hygiene (§6.1)

The subtraction pattern is already correct everywhere - keep it. What is missing
is the second half of §6.1: capture `millis()` once per pass and reuse it.
Today `millis()` is called from `printTime()`, `changeState()`,
`buttonWasJustPressed()`, `updateStateMachine()`, and `printHeartbeat()`, so a
single pass compares against several slightly different time bases.

```cpp
void loop() {
  esp_task_wdt_reset();
  app.loopOnce(millis());
}
```

and `now_ms` threads down through `advance()`, `wasJustPressed()`, `update()`,
and `logHeartbeat()` as a parameter - the same convention as the Allosaurus
sketch's `now`.

### 3.8 Documentation (§8.1, §8.2)

- Every header opens with `#pragma once` and the §8.1 block, with the filename
  matching the file. `.cpp` files do not repeat it.
- Every public method gets a short Doxygen block **on the declaration in the
  `.h`**, with `@param`/`@return` where they add something the signature does
  not. Private helpers get a one-line `//` or nothing.
- Keep the rich provenance banner (Interactive / File / Description / Author /
  Date / Board / Notes / copyright) on the `.ino` only - that is what both
  `piston-dynamics.ino` and `esp32.ino` do, and the guide's §8.1 block is the
  form for `src/` headers.

**The single biggest risk in Tier 3 is losing prose.** The current header
comments are the best documentation this exhibit has, and a naive split
evaporates them. Explicit destinations:

| Comment in today's `.ino` | Destination |
|---|---|
| Board + pin list | `.ino` banner and README Pinout table |
| Strapping-pin reasoning (GPIO2/8/9) | `Config.h` beside the pin constants, `static_assert` message, README Pinout |
| Device-end pull-ups holding lines idle through bootloader | `TriggerOutput.h` header block |
| "Neither device reports back, the lockout is nothing but a timer" | `Config.h` beside `REPEAT_LOCKOUT_MS` |
| Why `DEBUG_SERIAL` blocks instead of comments | superseded by §7's mechanism; the *reason* (`Serial` blocks with no monitor attached) moves to the README Deployment section and the `setTxTimeoutMs(0)` line |
| "HIGH before OUTPUT" ordering | `TriggerOutput::init()` in `.cpp`, at the code it protects |
| Seeding button state at boot | `ButtonInput::init()` |
| "Logging time in the state we are leaving" | `App::changeState()` |
| "Read the button even when the press will be ignored" | `App::loopOnce()` |
| Why the heartbeat repeats the reset reason | `App::logHeartbeat()` |
| Lockout = `VIDEO_TIME` + pulse | replaced by the named `TOTAL_LOCKOUT_MS` (§2.1) |

Adopt `// NOTE:` and `// TODO:` for new comments (§8.3), sparingly enough to
stay greppable.

---

## 4. What is *not* changing

Worth stating so a reviewer does not go looking:

- The state machine's shape and every timing value. This plan is a restructure,
  not a behaviour change - except where §3.4 flags a discrepancy that needs a
  decision.
- The active-LOW polarity, the pin assignments, and the boot-safe output
  ordering.
- The debounce algorithm, which is correct.
- `delay(config::SERIAL_SETTLE_MS)` in `setup()` stays - §6 permits `delay()` in
  `setup()` for settling, and it only exists in debug builds anyway.

---

## 5. Commit sequence (§9.1, §9.3)

Every commit compiles and is flashable. Prefixes keep `git log --oneline`
skimmable; the `style:` commit contains no functional change, so it is safe to
skim past.

| # | Commit | Tier |
|---|---|---|
| 1 | `chore: initialize repo with clang-format, clangd, gitignore` | 1 |
| 2 | `style: reformat sketch with clang-format` | 1 |
| 3 | `chore: move sketch into nameplate-controller, docs into docs/` | 1 |
| 4 | `chore: pin esp32 platform in sketch.yaml` | 1 |
| 5 | `feat: add Config.h with all tunables in config::` | 2 |
| 6 | `feat: add Debug.h and replace bare Serial with macros` | 2 |
| 7 | `refactor: replace state constants with enum class AppState` | 2 |
| 8 | `refactor: use fixed-width integer types` | 2 |
| 9 | `feat: subscribe the loop task to the task watchdog` | 2/3 |
| 10 | `refactor: extract ButtonInput` | 3 |
| 11 | `refactor: extract TriggerOutput` | 3 |
| 12 | `refactor: extract App and thin the .ino` | 3 |
| 13 | `docs: add README with pinout, deployment, and architecture` | 1/3 |

Ordering rationale: formatting lands before restructuring so the mechanical
reflow never shares a diff with a real change, and the file moves land before
the content edits so `git log --follow` survives. Branch (`refactor/…`) for
10-12 if they span more than one sitting; 1-9 can go straight to `main`.

---

## 6. Verification

Compilation is necessary but nowhere near sufficient - this exhibit's failure
modes are all at the boot and trigger boundaries.

**Build (after each commit):**

```bash
arduino-cli compile --fqbn esp32:esp32:sparkfun_pro_micro_esp32c3 nameplate-controller
arduino-cli compile --fqbn esp32:esp32:sparkfun_pro_micro_esp32c3 \
  --build-property "compiler.cpp.extra_flags=-DDEBUG_LEVEL=0" nameplate-controller
```

Both levels must compile warning-clean. `DEBUG_LEVEL=0` is what ships, and it is
the build where an unused-variable or format-string mistake hides.

**Bench, before Tier 3 is called done:**

1. **No spurious trigger at power-up or reset.** Scope or LED on both trigger
   lines through a power cycle, a reset-pin press, and a USB re-plug. This is
   the regression the `HIGH`-before-`OUTPUT` ordering exists to prevent and the
   one most likely to break in a refactor.
2. **Button held down at boot** produces no trigger, and one clean press after
   release does.
3. **Pulse width** measures ~100 ms on both lines, simultaneously.
4. **Press during lockout** is discarded, not queued - hammer the button through
   a full cycle and confirm exactly one trigger, with `presses ignored` rising.
5. **Total lockout** measures as expected (~6.6 s as built) and matches whatever
   number §3.4 settles on.
6. **Heartbeat** appears every 10 s in a debug build with the correct state and
   last-reset reason.
7. **Watchdog does not misfire.** Run 10+ minutes idle and 10+ minutes under
   button abuse; `last reset` must still read "power on". Then confirm it *does*
   fire by temporarily adding a `while (1) {}` to a scratch build - a watchdog
   nobody has seen bite is a watchdog nobody knows is subscribed.
8. **Release build with no serial monitor attached** runs the button correctly
   for several minutes - the failure mode the original `DEBUG_SERIAL` comment
   warns about.

Rollover safety (§6.1) cannot be bench-tested in a 49.7-day window; it is
established by inspection - every comparison must be `now - then >= INTERVAL`,
never `now > then + INTERVAL`.

**Then tag the flash (§9.2).** Until that tag exists, the repo cannot answer
what is running on the exhibit.

---

## 7. Open questions

These need answers from you, not from the code. Only the first two block work.

1. **Is this exhibit installed and running?** If yes, the guide's own advice is
   to stop after Tier 1-2 and fold Tier 3 into the next functional change.
2. **Do the two exhibits' lockouts actually differ?** If not, delete the variant
   mechanism instead of reviving it (§3.4).
3. **Which number is right - 5 s or ~20 s of video, and 5.5 s or 6.6 s of
   lockout?** The sketch and `ARCHITECTURE-OPTIONS.md` disagree (§3.4).
4. **Sketch role name** - `nameplate-controller`, or something better?
5. **Is `HARDWARE-PROTECTION.md`'s circuit actually built?** The README's
   Hardware section has to describe what is installed, not what was specified.
6. **Where is the schematic?** `docs/` needs the wiring diagram §8.4 requires.
