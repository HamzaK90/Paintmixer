# PaintMixer

**An automated paint mixing machine. Pick a color on your phone, get that color
in a cup.**

Five syringe pumps dispense Cyan, Magenta, Yellow, Black and White in
millilitre-accurate amounts, and a mixer stirs the result. A pigment-mixing
model solves the hard part: *given a target color, how much of each paint?*

Graduation project. Built to do what a commercial in-store tinting machine does,
for a few hundred dollars of hobby parts.

![The pump bank](docs/images/pump-bank.jpg)

## How it works

The phone is the interface and does all the color math. The ESP32 hosts the WiFi
network the phone joins, serves the app, and relays recipes. The Mega moves the
liquid. No router, no cloud, no internet — the machine carries its own network
and its own copy of the app.

```mermaid
flowchart LR
    P["📱 Phone<br/><i>Mixbox engine<br/>+ recipe search</i>"]
    E["ESP32<br/><i>WiFi AP · web server<br/>· display driver</i>"]
    N["Nextion<br/>touchscreen"]
    M["Arduino Mega<br/><i>pumps · mixer<br/>· tank sensors</i>"]
    PU["5× syringe pumps<br/>C M Y K W"]
    MX["Mixer motor"]
    S["5× tank sensors"]

    P -->|"HTTP<br/>/recipe?C=..&M=.."| E
    E <-->|"UART 9600<br/>MIX: / STATUS:"| M
    E <-->|"UART 9600"| N
    M --> PU
    M --> MX
    S --> M
```

Why this split: a phone has vastly more compute than an ESP32, so the search
runs there in milliseconds. The firmware never sees a color — only five
millilitre values — which keeps it small enough to trust.

### Solving for the recipe

Color mixing is nonlinear and has no closed-form inverse. Blue and yellow paint
make green; blue and yellow *light* make grey. So instead of inverting anything,
the engine builds an accurate forward model and searches it:

1. **[Mixbox](https://scrtwpns.com/mixbox)** predicts what real pigments do when
   mixed, interpolating in a Kubelka–Munk latent space rather than in RGB.
2. Candidate recipes are scored by **ΔE in CIE-Lab**, which tracks how different
   two colors actually *look* — unlike RGB distance.
3. A **multi-start hill climber** runs from nine seeds, including the textbook
   CMYK formula, and keeps the best. A few milliseconds on a phone.
4. **Physical constraints** apply last: anything under 2 ml per pump is dropped
   (a stepper cannot dose it accurately), and totals under 50 ml raise a warning.

The base paint colors are measured from white-balanced photographs of real dried
swatches, not taken from a catalogue. Full detail in
[docs/color-engine.md](docs/color-engine.md).

What the engine actually returns, for a 100 ml batch:

| Target | ΔE | Recipe |
|---|---|---|
| Mid grey | **0.0** | C 7.1 · M 4.7 · Y 6.2 · K 31.4 · W 50.5 |
| Skin tone | **2.7** | M 16.5 · Y 28.6 · W 54.9 |
| Forest green | **7.3** | C 22.5 · Y 38.9 · K 38.6 |
| Neon cyan | **35.1** | *out of gamut — closest reachable match* |

The last row is the honest one: five pigments cannot make neon cyan, and the
engine says so rather than returning a confident wrong answer.

## Hardware at a glance

| | |
|---|---|
| **Controllers** | ESP32 WROOM-32 · Arduino Mega 2560 |
| **Display** | Nextion NX4832F035, 3.5" resistive touch |
| **Pumps** | 5 × NEMA 17 driving 60 ml syringes in 3D-printed lead-screw frames |
| **Drivers** | 1 × TB6600 + 4 × YS DIV268N |
| **Valves** | 2 mechanical check valves + a T-junction per pump — no solenoids |
| **Mixer** | DC gear motor via L298N, PWM speed |
| **Sensing** | 5 × HC-SR04 ultrasonic tank level sensors |
| **Power** | 12 V 5 A supply + buck converter to 5 V |
| **Accuracy** | 223 steps/ml · 2 ml minimum per color · 50 ml minimum total |

![The electronics bay](docs/images/electronics-bay.jpg)

Wiring, full pinouts and the 5 V → 3.3 V level shifting are in
[docs/hardware.md](docs/hardware.md).

## Try it without building anything

Open [`firmware/esp32_controller/data/index.html`](firmware/esp32_controller/data/index.html)
in any browser. The picker, the engine, the search and the ΔE readout all run
locally — no build step, no server, no internet. Only **Send** needs the
machine.

## Repository layout

```
firmware/
├─ esp32_controller/          WiFi AP, web server, Mega link, display driver
│  ├─ esp32_controller.ino
│  └─ data/                   the web app — flashed to LittleFS
│     ├─ index.html           UI + color engine, single self-contained file
│     └─ mixbox.js            pigment mixing library (bundled: no internet on the AP)
├─ mega_driver/               pumps, mixer, tank sensors, EEPROM state
│  └─ mega_driver.ino
└─ tests/                     bench sketches, in bring-up order
   ├─ testing_the_pump/       one pump, dispense/fill/volume tracking
   ├─ test_ultra_sonic/       one distance sensor
   ├─ pwm_dc/                 mixer motor
   └─ esp32_webserver_only/   phone → WiFi → ESP32, no Mega

docs/                         hardware, protocol, color engine, calibration
```

`firmware/esp32_controller/data/` holds the **only** copy of the web app. It is
both what gets flashed and what you open in a browser.

## Documentation

| | |
|---|---|
| [Hardware](docs/hardware.md) | BOM, pinouts, level shifting, power, pump mechanics |
| [Protocol](docs/protocol.md) | Every HTTP and UART message, plus the serial test commands |
| [Color engine](docs/color-engine.md) | Mixbox, the search, ΔE, the constraints |
| [Calibration](docs/calibration.md) | Volume and color calibration, paint thinning, measured values |
| [Build & flash](docs/build-and-flash.md) | Toolchain, LittleFS, bring-up order |
| [Lessons learned](docs/lessons-learned.md) | What went wrong first, and why |
| [Project report](docs/report/Graduation_Project_Report.pdf) | The full written report |

## Status and honest limitations

The machine is built and working end to end: phone → WiFi → ESP32 → Mega →
pumps → mixer, with tank levels and syringe volumes on the display and state
surviving a power cycle.

What it does not do:

- **The gamut is small.** Five pigments — with a blue-leaning phthalo standing in
  for cyan — cannot reach vivid turquoise, neon, or highly saturated colors. The
  engine returns its closest reachable match and flags the poor ΔE rather than
  pretending.
- **Dispensing blocks.** The Mega's step loop is synchronous, so it does not
  answer status requests mid-pour and the display freezes until the pour ends.
  Fixing it needs a step-timer state machine.
- **Calibration is mid-revision.** The shipped color values were measured on
  thick unthinned paint. A later session fitted per-pigment **tinting strengths**
  and cut prediction error from ΔE ≈ 28 to ≈ 6.6, but it is documented rather
  than merged — it changes every recipe and wants hand-mixed validation first.
  Black's strength is still an estimate.
- **No flow verification.** A clog, an air lock and an empty reservoir all look
  like a successful dispense.

## License

Original work — firmware, web app, documentation — is
[MIT](LICENSE) licensed.

⚠️ The bundled [Mixbox](https://scrtwpns.com/mixbox) library is **CC BY-NC 4.0
(non-commercial)**, which makes this project as a whole non-commercial as
distributed. See [THIRD-PARTY.md](THIRD-PARTY.md).
