# Calibration

Two independent things need calibrating, and confusing them wastes a lot of
time:

1. **Volume** — how many stepper pulses equal one millilitre.
2. **Color** — what the base paints actually look like, so the engine's
   predictions match what comes out of the machine.

Both are tied to the exact consistency of the paint. Thin the paint and both
must be redone.

## Volume calibration

| Setting | Value |
|---|---|
| Microstepping | 200 pulses/rev (full step) |
| Driver current | 1.5 A |
| Mechanical ratio | 2 revolutions ≈ 1 ml |
| **`STEPS_PER_ML`** | **223** |

Arrived at by dispensing a known volume, weighing or measuring the result, and
adjusting. The tested range was 200–223, and 223 was the best fit.

To recalibrate: prime the pump, `P1 SET 60`, `P1 D 10`, measure what actually
came out, and scale `STEPS_PER_ML` by `commanded / measured`.

### Rules that matter

- **Always calibrate with liquid in the syringe.** Air compresses; a dry
  calibration is meaningless.
- **Prime first.** Purge all air before any real job.
- Fill and dispense differ slightly through backlash — roughly 0.5 ml over a
  5 ml stroke, under 3%, and accepted.
- **Minimum total mix: 50 ml.** Below that, a 0.5 ml error is a large fraction
  of a component.
- **Minimum per color: 2 ml.** Below that the motor barely moves and backlash
  dominates the dose.

Both minimums are enforced in the web app so an impossible recipe is never
sent.

## Paint preparation

Pébéo Studio Acrylics, high viscosity, 100 ml tubes.

| Pump | Paint | Pigments | Opacity |
|---|---|---|---|
| C | Cyan Primary | PB15:3 + PW6 | transparent |
| M | Magenta Primary | PV19 + PR146 | opaque |
| Y | Lemon / Cadmium Yellow | PW6 + PY111 | semi-opaque |
| K | Mars Black | PBk7 + PBk11 | opaque |
| W | Titanium White | PW6 | opaque |

These are not pure single-pigment primaries. Several contain white or a second
pigment. Mixbox does not care — it only needs the real measured color — but it
does explain their behaviour:

- The "cyan" is really a phthalo **blue**, not a process cyan. It skews every
  green and turquoise.
- The magenta is a dark quinacridone masstone that tints out to bright pink.
- The yellow is weak because it already contains white.

### Thinning

Straight from the tube, high-viscosity acrylic holds its shape when the tube is
flipped. It cannot be pumped — the **refill stroke** cannot draw it in cleanly.

Current ratio: **100 ml paint : 33.3 ml water (3:1)**, i.e. 25% water of the
total mix. Result is a pourable "shampoo that falls" consistency with the color
essentially unchanged (95–99%).

- **Ceiling: ~45 ml water per 100 ml paint** (~31% of total). Past that the
  pigment settles and separates, ruining consistency, and the binder weakens.
  Use an acrylic flow or pouring medium instead of more water.
- Thin **all five to the same ratio**, stir thoroughly, and **strain each one** —
  lumps clog check valves.
- **Record the ratio.** A differently-thinned refill invalidates the calibration.
- **The refill stroke is the test, not the feel.** If the syringe fills fully
  with no air gulps, the consistency is right. Do not over-thin.

## Color calibration

Replacing guessed pigment colors with measurements of the real paint.

### Procedure

1. Paint thick opaque swatches of each base on white A4. Also paint **known
   mixes** at fixed ratios (e.g. 1 ml magenta + 3 ml white). Label everything.
2. Let them **fully dry** — acrylic dries darker. Always measure dry.
3. Photograph all swatches together **with the white paper in frame**, under
   **natural daylight**.
4. White-balance in Photoshop: Levels → white-point eyedropper → click the paper
   until it reads ~255 and neutral. Set eyedropper Sample Size to
   **5 by 5 Average**.
5. Sample each swatch. Those RGB values go into the engine.
6. Fit base colors and tinting strengths against the measured mixes offline.

Step 1's *mixes* are the part people skip, and they are what makes the whole
exercise worthwhile — a swatch tells you a pigment's color, but only a mix tells
you how strongly it asserts that color.

### Lighting — the part that went wrong first

- **The white paper is the anchor.** It must read ~255 and neutral. If it reads
  dark or tinted, the whole photograph is unusable. Always include it.
- **Fluorescent and neon light are unusable.** Their spectrum is spiky and
  gappy (low CRI) and no amount of white-balancing recovers it. The symptom was
  unmistakable: yellow + cyan photographed as blue-teal instead of green, and
  magenta came back as pure red with its blue channel crushed to zero.
- **Underexposure destroys weak channels**, clamping them to 0. Brighten until
  the paper is ~255, without clipping.
- **Good sources:** daylight (best), high-CRI LED ("CRI 90+", "daylight"), or
  incandescent/halogen — warm, but full-spectrum and it white-balances cleanly.
- **Sanity-check a mix with an obvious answer.** Yellow + cyan should trend
  green. But remember that unequal tinting strength can legitimately skew a 1:1
  mix, so do not "fix" a result that is merely surprising.

The final usable dataset was shot in sunlight.

## Values currently shipping

From [`index.html`](../firmware/esp32_controller/data/index.html), measured
masstones from the first white-balanced photo session, white paper normalized
to 255:

| Pump | RGB |
|---|---|
| C | `4, 39, 95` |
| M | `125, 10, 30` |
| Y | `225, 206, 68` |
| K | `8, 8, 8` |
| W | `222, 224, 213` |

Mixed by raw volume, with no tinting-strength weighting.

## The unmerged improvement: tinting strength

A second measurement session went further and fitted **tinting strengths** —
a per-paint multiplier applied to volume before mixing, capturing the fact that
a strong pigment counts for more per millilitre than a weak one.

Fitting base colors and strengths against 5 real measured mixes (offline, using
the npm `mixbox` package and a search over strengths minimizing total ΔE) cut
average prediction error from **ΔE ≈ 28 to ΔE ≈ 6.6**, with two of the five
mixes landing near ΔE 1.

| Pump | RGB | Strength | Note |
|---|---|---|---|
| C | `17, 76, 154` | 3.04 | strong |
| M | `205, 18, 38` | 2.09 | strong |
| Y | `255, 251, 68` | 0.66 | weak — diluted by its own white |
| K | `8, 8, 8` | 3.0 | **estimated, not measured** |
| W | `255, 255, 255` | 1.0 | reference |

The fitted strengths explain something visible in every hand mix: cyan and
magenta dominate, and yellow disappears.

**This is not in the shipped engine.** Merging it means multiplying each
volume by its strength and renormalizing before calling `mixToRgb`, and
replacing the RGB table above. It is a real accuracy improvement, but it
changes every recipe the machine produces, so it should be validated by
hand-mixing before it is trusted.

Both of these measurement sessions were done on **thick, unthinned paint**.

### Reproducing the fit

`package.json` declares the `mixbox` npm package for exactly this — running the
forward model offline in Node, over a search of candidate strengths, against
the measured mixes. The fitting script itself was not kept.

## Outstanding

- [ ] **Calibrate black's tinting strength.** Currently estimated at 3.0. Mix
      1 ml black + 9 ml white, dry, photograph in sunlight, fit.
- [ ] **Recalibrate everything at the final thinned consistency.** Both sessions
      used thick paint; the machine runs on 3:1 thinned paint.
- [ ] **Validate recipes by hand.** Mix the predicted ratios by hand, compare
      against the predicted swatch, and confirm the ΔE badge is honest.
- [ ] Decide whether to merge the strength-weighted model above.
