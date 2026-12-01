# GPIO Protection for Long Cable Runs and Visitor-Facing Inputs

Field notes and design guidance from the Allosaurus Nameplate build.
Written for anyone maintaining this exhibit or designing the next one.

---

## Why this exhibit needs it

The numbers drive every decision in this document:

- **Hundreds of visitors per day**, most of them arriving across carpet. Shuffling
  feet on carpet in dry air routinely charges a person to several kilovolts.
- **Children hammering the button.** Assume the worst mechanical and electrical
  abuse the enclosure can survive, not typical use.
- **A long cable run** from the controller enclosure to the button in the
  nameplate.
- **Unattended operation.** Nobody is watching when it fails, and a failure looks
  identical to "the exhibit is boring" from a visitor's perspective.

An unprotected microcontroller GPIO on the end of a long cable in a public space
is not a robustness question. It is a scheduled failure.

---

## Two separate threats

They get confused constantly. They have different mechanisms, different energy
levels, and different countermeasures.

### Threat 1: Cable-borne transients

**This is the one that actually took our board down during commissioning.**

A long cable is not a wire. It is a capacitor, an inductor, and a transmission
line at the same time.

- **It stores charge.** Roughly 50–100 pF per metre between conductors and to
  surroundings. A 10 m run is around a nanofarad, held at 3.3 V by the pull-up.
- **It has no series impedance.** When the button closes, the discharge is
  limited only by the cable's characteristic impedance (~100 Ω) and contact
  resistance (milliohms). Peak current lands in the tens of milliamps in a few
  nanoseconds.
- **It reflects.** At those edge rates the cable behaves as a transmission line.
  The step launched at the button travels to the board, hits an unterminated
  high-impedance pin, and reflects. The ringing swings the pin **below ground**.

That last point is the failure mechanism. Push a GPIO more than about 0.3 V below
GND and the substrate diode forward-biases, injecting current directly into the
die. That current does not stay in the I/O cell — it disturbs internal rails and
the power-on-reset circuitry.

**Observed symptoms in this project:**

| Observation | What it meant |
|---|---|
| Shorting pin 5 to GND at the board: never failed | No cable, no stored charge, no reflection |
| Same short at the far end of the long run: reset after a few tries | Cable was the variable |
| Reset reason read `power on`, never `brownout` | Nanosecond substrate injection tripped the POR circuit directly. The brownout detector watches the rail on a microsecond timescale and never saw it. |
| Intermittent, not every press | Stored charge varied with humidity and handling; contact bounce pattern differed each time |
| Failed on the workbench, away from the installation | Ruled out EMI from the amplifier and building wiring. The cable itself was the problem. |
| **A single 1 kΩ series resistor eliminated it** | Confirmed current injection through the pin |

Note the diagnostic trap: we expected `brownout` and got `power on`. Both indicate
a power-domain event, but they are not the same. `brownout` means the rail sagged
measurably. `power on` means the reset domain was disturbed faster than the
detector could characterise — which points at injected current, not at a weak
supply.

### Threat 2: Human-body ESD

A visitor at a few kilovolts touching a metal button. Orders of magnitude more
energy than a cable transient, delivered in under a nanosecond.

This threat did **not** appear during our bench testing and cannot be reliably
reproduced on demand. Its absence from test results is not evidence of safety —
it is evidence that the test conditions were humid enough, or the tester
grounded enough, that it did not happen that day.

The countermeasure is different: a series resistor slows and limits a cable
transient, but a direct kilovolt strike needs somewhere to *go*. That is what the
TVS and the body bonding are for.

---

## The protection topology

**Order matters more than component values.** This is the single most common
mistake — fitting the right parts in the wrong sequence.

```
                    ENCLOSURE WALL
                          |
  button  ————————————————+———+—————[ 1k ]—————+—————  GPIO pin
  (long cable)            |   |                |
                          |  TVS            0.15uF        [ 10k ]
                          |   |                |             |
                         GND GND              GND          +3V3
                       (chassis, short lead)
```

Reading it as an engineer would:

1. **TVS at the point of cable entry**, before anything else. Its job is to shunt
   the strike to ground *before* it propagates further into the enclosure. A TVS
   placed next to the pin, downstream of the resistor, is protecting the wrong
   side of the problem.
2. **Series resistor next**, at the board end. This is the workhorse. It damps
   the transmission line, limits any residual current, and slows the edge.
3. **Capacitor at the pin**, forming an RC with the series resistor.
4. **Pull-up to 3V3** anywhere convenient on the pin side.

### Why the series resistor does so much

It attacks all three cable problems simultaneously:

- **Limits current.** A 5 V undershoot now produces ~5 mA instead of amps — far
  below what disturbs the die.
- **Damps the line.** 1 kΩ against a ~100 Ω cable absorbs the reflection instead
  of bouncing it back at the pin.
- **Slows the edge.** With the pin's own capacitance it turns a nanosecond edge
  into microseconds, and slow edges do not couple into the substrate.

It does not make the transient disappear. It makes it harmless before it reaches
silicon.

**Put it at the board end.** At the button end, the cable still connects directly
to the pin and none of the above applies.

---

## Component selection

### Series resistor — and its hard ceiling

The resistor forms a divider with the pull-up. Too large and a pressed button no
longer reads as LOW.

With a 10 kΩ external pull-up and the ESP32-C3's ~0.25 × VDD (≈0.83 V) input
threshold:

```
V_low = 3.3 V × R_series / (R_series + R_pullup)

  1 kΩ  →  0.30 V   comfortable
  2.2 kΩ →  0.59 V   acceptable
  3.3 kΩ →  0.82 V   at the threshold — do not go here
  4.7 kΩ →  1.06 V   button no longer registers
```

**1 kΩ is the right value.** It is large enough to solve the problem and leaves
roughly 0.5 V of margin against the logic threshold.

If the MCU's internal pull-up is also enabled, it sits in parallel with the
external one (10 kΩ ∥ 45 kΩ ≈ 8.2 kΩ), giving 0.36 V. Still fine.

> **Design choice:** leave the internal pull-up enabled even with an external
> resistor fitted. If the external resistor or its solder joint ever fails, the
> pin still has a defined level instead of floating. A floating input on a long
> cable produces phantom triggers — we saw exactly that early in this build.

### Pull-up resistor

- **External 10 kΩ**, not the internal ~45 kΩ alone. A stiffer line is harder for
  noise to move, and the internal pull-up is both weak and loosely specified.
- Do not go below ~4.7 kΩ without checking the current the switch must carry.

### Capacitor

- **0.1 µF is nominal; 0.15 µF is what we fitted** and is equally fine.
- With 1 kΩ that is a 150 µs filter — three orders of magnitude below the 25 ms
  software debounce, so it changes nothing functionally.
- It absorbs what the series resistor slows down.

### TVS diode

Requirements for a 3.3 V logic input:

- **Unidirectional**, not bidirectional. The signal never goes below ground in
  normal use, and a unidirectional part clamps negative excursions at one diode
  drop (~0.7 V). Since negative undershoot is the actual failure mechanism, that
  is exactly the behaviour wanted.
- **Standoff voltage above 3.3 V** so it does not conduct or leak normally.
- **Capacitance is irrelevant.** A button is DC. High-capacitance parts are cheap
  and, if anything, filter better.

True 3.3 V standoff parts are mostly surface-mount (`SMAJ3.3A`, `PESD3V3L1BA`).
Through-hole families bottom out higher:

| Family | Package | Lowest standoff |
|---|---|---|
| SA5.0A | DO-15 | ~5.0 V |
| P6KE6.8A | DO-15 | ~5.8 V |
| P4KE6.8A | DO-41 | ~5.8 V |
| 1.5KE6.8A | DO-201AD | ~5.8 V |

Verify against the datasheet of the part you actually source; the "A" suffix
denotes unidirectional in these families.

**A 6.8 V part clamps around 10 V, well above the MCU's ~3.6 V absolute maximum,
and that is still acceptable here** — because the series resistor is downstream.
The TVS absorbs the bulk of the strike; the 1 kΩ limits what remains to about
10 mA, which the MCU's internal ESD structures handle indefinitely. **The TVS and
the series resistor only work as a pair.**

**Keep the TVS ground lead short.** Lead inductance is the usual reason a fitted
TVS underperforms its datasheet. A long, thin wire to ground substantially raises
the effective clamping voltage.

If a TVS is unavailable, a **3.3 V zener** across the line does most of the job.
Zeners are slower and not surge-rated, so it is a compromise — but paired with the
series resistor it is meaningfully better than nothing.

---

## Grounding and bonding

Half the failures in this build traced to grounds, not to signals.

### Bond the button's metal body

A metal anti-vandal button in a public space is an ESD collector. If the only
conductive path from its body into the circuit is through the switch contacts,
every discharge routes through your GPIO.

**Run a dedicated conductor from the button body and mounting frame to the
enclosure ground.** Give the charge a better path than the one through the
microcontroller.

Also verify, with the wires disconnected, that the body is **not** already
continuous with either switch terminal. If it is — by design, by a stray strand,
or through the mounting hardware — every touch injects directly onto your ground
net.

### One ground reference, bonded at one point

Multiple independent AC-DC supplies each have their own floating 0 V. A signal is
a voltage *relative to ground*; if two devices do not share a ground reference,
the signal has no defined meaning at the receiving end.

- **Bond all DC 0 V rails at a single point.** Star topology, not daisy-chain.
- **Route signal grounds to logic ground, never to a high-current return.** An
  amplifier pushes amps through its speaker return; sharing that path modulates
  your reference and produces both audible hum and noise on the signal line.
- **Watch for floating supplies.** A two-prong, double-insulated supply has
  Y-capacitors that leave its DC output at roughly half mains voltage relative to
  earth — current-limited and harmless to touch, but capable of a substantial
  transient when something bonds it to earth.

**Diagnostic:** power the system up with a signal cable connected at the far end
but disconnected at the board, then measure between that cable's return conductor
and the board's GND pin, on **AC volts** first. Near 0 V means the grounds are
properly bonded. Tens of volts AC means floating-supply leakage, and you have
found your fault.

### Land the button return directly on the board's GND

Not on the chassis, not on another device's 0 V, not on an earthed frame. One
dedicated pair, both ends terminating where they should, nothing else sharing
that return.

---

## Cable selection and routing

- **Twisted pair.** Twisting cancels loop area, which is what induced currents
  scale with. Two conductors run separately, or opposite ends of a ribbon, form a
  large loop that picks up from anything switching nearby.
- **Shielded** if the run passes near mains, lighting circuits, or speaker cable.
  Ground the shield at the **board end only** — grounding both ends creates a
  loop.
- **Keep away from speaker cable.** A 30 W amplifier output is an aggressive
  noise source. Where crossing is unavoidable, cross at right angles rather than
  running parallel.
- **Strain relief at both ends.** Cable glands or anchors, so a tug loads the
  enclosure and never the solder joint or terminal.
- **Screw terminals or keyed connectors**, not soldered wires, for anything
  leaving the board. Service access matters over a ten-year exhibit life, and
  keyed connectors prevent a reversed supply during a future call-out.

---

## Supply-side protection

- **Bulk capacitance at the board's supply input** — 470 µF electrolytic plus
  0.1 µF ceramic, physically at the board rather than at the supply. Even a clean
  supply sags over a few metres of thin wire, and the brownout detector will reset
  the chip when the rail dips.
- **Separate supplies for amplifier and logic.** A 30 W amplifier's current spikes
  must not share a rail with a microcontroller.
- **Enclosed, listed supplies** rather than wall warts, for continuous duty in a
  public building. Check what your local electrical requirements accept for a
  permanent installation.
- **Adequate conductor gauge for the amplifier feed.** 30 W at 12 V is ~2.5 A, and
  voltage drop over thin wire is real at that current.
- **Both supplies on the same switched circuit** so the exhibit powers up and down
  as a unit.

---

## Diagnostics

### Read the reset reason

The chip knows why it restarted. On ESP32, `esp_reset_reason()` turns "it keeps
resetting" into a specific cause. Print it at startup **and** on a periodic
heartbeat — a reset drops the USB port, so the startup line is usually gone before
a monitor can be reopened.

| Reason | Interpretation |
|---|---|
| `power on` | Rail lost entirely, or the reset domain was disturbed by injected current. **This is what a cable transient looks like.** |
| `brownout` | Rail sagged measurably. Points at supply capacity, wiring, or load spikes. |
| `external reset pin` | Something is pulling EN low — noise coupling onto the reset line. |
| `panic` / watchdog | Not a power problem. Look at firmware. |

### Bisect physically, not theoretically

The sequence that solved this build, in order:

1. Short the input at the board with a jumper. Fails? The problem is not the cable.
2. Short at the far end of the cable, button removed from circuit. Isolates cable
   from button.
3. Press with an insulating tool. Isolates the operator's body from the mechanism.
4. Move the whole assembly to a bench, away from the installation. Isolates the
   cable from the environment.
5. Add the series resistor. If the failure vanishes, it was current injection.

**Run a control test.** Leave the system powered and untouched for as long as the
test takes, and confirm it does *not* reset on its own. Intermittent faults are
where correlation gets assumed. Compare 20 presses at the board against 20 at the
cable, counting failures — not three tries versus one.

---

## Checklist for the next exhibit

Design in, do not retrofit:

- [ ] 1 kΩ series resistor on every off-board digital input, at the board end
- [ ] 0.1 µF from pin to ground at the MCU
- [ ] 10 kΩ external pull-up; leave the internal pull-up enabled as backup
- [ ] Unidirectional TVS at the cable entry point, short ground lead
- [ ] Metal button body and frame bonded to enclosure ground with its own conductor
- [ ] Twisted pair for the button run; shielded if routed near mains or speakers
- [ ] Signal return landed directly on board GND, not chassis or another device
- [ ] All DC 0 V rails bonded at a single point
- [ ] Bulk capacitance at the board's supply input
- [ ] Strain relief at both cable ends
- [ ] Status indicator visible without a laptop
- [ ] `esp_reset_reason()` reported on startup and heartbeat

---

## Lessons from this build

**The protection was reactive, not designed in.** The 1 kΩ resistor solved a real
failure, but it was found in the field after installation, by bisection, over
several days. On a long visitor-facing input, that circuit should have been in the
schematic from the first sketch. The cost of fitting it up front is under a
dollar. The cost of finding it in the field was a week of diagnosis and a
site visit.

**Absence of failure in testing is not evidence of protection.** The board ran
hundreds of clean presses on a bench before the long cable was fitted. It ran
hundreds more after the resistor was added. Neither test exercised human-body ESD,
which is the threat with the most energy and the one that will arrive on a dry
January day with a school group on the carpet.

**Instrument before you theorise.** Two working hypotheses — ground-potential
difference between supplies, and supply hiccup — were both eliminated by a single
test that turned everything else off. The reset reason then ruled out an entire
category of cause. Measurement closed this out; reasoning alone did not.
