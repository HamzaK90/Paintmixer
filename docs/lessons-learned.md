# Lessons learned

Things this project got wrong first. Most cost more time than the work they
were part of.

## Architecture

**The phone replaced the touchscreen as the primary UI.** The original design
put a Nextion display in charge: touchscreen → ESP32 → Mega. Serving a web app
from the ESP32's own access point turned out to be strictly better — a real
color picker on a device with a good screen, no display memory limits, no HMI
editor round-trip to change a label, and the color math runs on hardware that
is thousands of times faster than the microcontroller. The Nextion stayed on as
a status display and a physical MIX button, which is what it is actually good
at.

**Put the heavy computation on the client and keep the firmware dumb.** The
ESP32 never sees a color, only five millilitre values. The 5-second cancel
window is browser-side too, so the firmware needs no cancel state, no timers
and no pending-job concept. Every feature kept out of the firmware is a feature
that cannot crash the machine.

## Software

**Bundle dependencies locally.** The ESP32's access point has no internet. A
CDN `<script>` tag fails silently and the app dies with no obvious cause. This
is why `mixbox.js` is committed to the repo.

**The native mobile color input is not usable.** `<input type="color">` opens a
different OS dialog on every platform and is awkward on all of them. A custom
HSV picker — saturation/value box, hue slider, pointer events,
`touch-action:none` — behaves identically on phone and desktop and took an
afternoon.

**Phones cache hard.** After re-flashing the filesystem, the phone serves the
old app from cache. Hard-refresh or reopen the tab. This wastes real debugging
time because the symptom looks like a failed upload.

**LittleFS upload and sketch upload are separate operations.** Uploading the
filesystem alone leaves the WiFi network absent, because the sketch never
changed. Uploading the sketch alone leaves the server with no files to serve.

**Delete duplicated files instead of documenting the copy step.** The web app
once existed in four folders and the docs said to copy it into two of them
before every flash. A manual sync step is a bug waiting for a deadline.

## Color and paint

**Calibrate from real mixes, not just swatches.** A swatch gives a pigment's
color. Only a mix reveals its **tinting strength** — and strength is why cyan
and magenta dominate and yellow disappears. Fitting strengths against five
measured mixes cut prediction error from ΔE ≈ 28 to ΔE ≈ 6.6.

**Neon and fluorescent light are unusable for color measurement.** Their
spectrum is spiky and gappy, and white-balancing cannot recover what was never
captured. The symptom was clear once recognised: yellow + cyan photographed as
blue-teal instead of green, and magenta came back as pure red with its blue
channel at zero. Shoot in daylight.

**The white paper in frame is the calibration anchor.** If it does not read
~255 and neutral after white-balancing, throw the photo away.

**Underexposure destroys data.** Weak channels clamp to 0 and no amount of
post-processing brings them back.

**Acrylic dries darker.** Always measure dry swatches.

**Masstone is not undertone.** Quinacridone magenta is nearly black at full
thickness and bright pink when thin. Mixbox takes a single value; the
tinting-strength fit is what compensates.

**Five pigments have a small gamut.** Vivid turquoise, neon, and highly
saturated colors are physically unreachable — especially since the "cyan" is
really a blue-leaning phthalo. Report the closest match honestly instead of
pretending.

**High-viscosity paint cannot be pumped, and the refill stroke is the test.**
Not how it feels or pours — whether the syringe refills fully without gulping
air. Water past ~45 ml per 100 ml paint makes pigment settle and separate; use
a flow medium instead.

**Volume calibration is tied to consistency.** Change the thinning ratio and
both the volume and the color calibration are invalidated.

## Hardware

**EasyNextionLibrary crashes the ESP32 when WiFi is active.** Its
`NextionListen()` and `readStr()` were the cause. Plain `Serial2` reads with
manual frame parsing (`23 01 FF FF FF`) are stable and are what the final
firmware uses.

**Nextion basic series has no `.length` or `.substr`.** Any string logic has to
happen on the ESP32. Design the protocol accordingly.

**Nextion globals need declaring on both pages** with global scope, or
addressing as `page1.var`.

**Some Nextion text components need writing twice** before they visibly
refresh.

**ESP32 GPIO9 and GPIO10 are flash pins.** Using them for UART causes garbage
data and crashes. This one looks exactly like a wiring fault.

**The MB102 breadboard supply is too weak** at ~700 mA. It was removed. Use a
12 V 5 A supply through a buck converter.

**Common ground is mandatory.** Two boards exchanging UART without a shared
ground produce intermittent garbage that reads as a software bug.

**5 V TX into a 3.3 V RX needs a divider.** 4.7 kΩ / 10 kΩ gives ~3.4 V. The
other direction is fine unshifted.

**Always calibrate pumps with liquid, never air.** Air compresses and every
reading is wrong.

**A stepper needs a mechanical stop or accurate bookkeeping.** The syringes
have neither an endstop nor an encoder — the Mega believes its own step count.
That is why volumes persist to EEPROM, and why `P<n> SET <ml>` exists for when
reality and bookkeeping diverge.

## Still open

Recorded honestly rather than quietly fixed:

- **Dispensing blocks.** `runMotor()` is a tight loop of `delayMicroseconds()`,
  and `mixerTimed()` calls `delay()`. While the Mega pours, it answers nothing —
  so the `LEVELS?` the ESP32 sends every 3 seconds goes unanswered and the
  screen freezes mid-pour. Fixing it means a step-timer state machine driven
  from `loop()`.
- **No serial RX overflow guard.** Those unanswered `LEVELS?` messages pile up
  in a 64-byte buffer during a long dispense. They are harmless — they parse as
  valid commands afterwards — but a partially-overwritten line could parse as
  something else.
- **No flow verification.** The machine cannot tell that paint actually moved.
  A clog, an air lock, or an empty reservoir all look like a successful
  dispense. The ultrasonic tank sensors could cross-check this and currently
  do not.
