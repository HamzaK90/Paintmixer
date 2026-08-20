# The color engine

All of this lives in
[`firmware/esp32_controller/data/index.html`](../firmware/esp32_controller/data/index.html)
and runs **in the phone's browser**, not on the ESP32. The microcontroller only
ever sees five numbers. That split is deliberate: a phone has orders of
magnitude more compute than an ESP32, the app can be updated by re-uploading a
file, and the firmware stays small enough to reason about.

## The problem

Given a target color, how many millilitres of Cyan, Magenta, Yellow, Black and
White produce it?

This is the inverse of color mixing, and the forward direction is already
nonlinear. Paint does not mix like light. Blue and yellow paint make green;
blue and yellow *light* make grey. Any RGB-averaging approach gets this wrong
immediately, which is why the naive CMYK formula alone is not good enough.

There is no closed-form inverse. So the engine builds an accurate forward model
and searches it.

## Step 1 — the forward model (Mixbox)

[Mixbox](https://scrtwpns.com/mixbox) predicts what real pigments do when mixed,
using a Kubelka–Munk style latent representation. Each base paint's measured RGB
is converted once to a latent vector:

```js
const baseLatents = BASES.map(p => mixbox.rgbToLatent(p.rgb));
```

Mixing is a weighted sum **in latent space**, converted back at the end:

```js
function mixToRgb(weights){
  const L = baseLatents[0].map(()=>0);
  for (let i=0;i<weights.length;i++){
    const zi=baseLatents[i];
    for(let j=0;j<L.length;j++) L[j]+=weights[i]*zi[j];
  }
  return mixbox.latentToRgb(L);
}
```

Doing the interpolation in latent space rather than RGB space is the entire
trick — it is what makes yellow + blue come out green.

## Step 2 — measuring error

Predicted and target colors are compared in **CIE-Lab**, not RGB, because
distance in Lab roughly matches how different two colors *look*. Equal RGB
distances can be visually obvious or invisible depending on where they sit.

sRGB is linearized, converted to XYZ with the D65 matrix, then to Lab, and the
error is the Euclidean distance (ΔE):

```js
function deltaE(a,b){
  const A=rgbToLab(a), B=rgbToLab(b);
  return Math.hypot(A[0]-B[0], A[1]-B[1], A[2]-B[2]);
}
```

Rough interpretation: **ΔE < 5** is an excellent match, under 10 is good, above
that the difference is clearly visible. The app shows this as a badge so the
user knows whether to trust the result before pouring real paint.

## Step 3 — the search

A multi-start hill climber. Nine starting points:

1. The classic CMYK formula (below) — usually close, and the reason the search
   converges fast
2. `[1,1,1,1,1]` — an even mix
3. `[0,0,0,0,1]` — pure white
4. Six random normalized vectors, to escape local minima the fixed seeds share

From each seed it perturbs one paint's weight at a time by `±step`,
renormalizes, and keeps any change that lowers ΔE. When no perturbation helps,
`step` shrinks by 0.6 and it tries again — coarse moves first, fine ones later.
It stops when `step` drops below 0.002 or after 400 iterations, and the best
result across all nine runs wins.

The whole thing finishes in a few milliseconds on a phone. There was no reason
to reach for anything more sophisticated.

### The fallback seed

The textbook hex→CMYK conversion, kept both as a search seed and as a safety
net:

```
R,G,B normalized 0–1
K = 1 - max(R,G,B)
C = (1-R-K)/(1-K)
M = (1-G-K)/(1-K)
Y = (1-B-K)/(1-K)
W = 0
```

On its own it ignores pigment behavior entirely, but it lands in the right
region of the space, which is exactly what a seed needs to do.

## Step 4 — from weights to millilitres

Normalized weights scale to the requested volume, then two physical constraints
apply:

```js
const MIN_TOTAL_ML = 50;   // below this, dosing error becomes a large percentage
const MIN_COLOR_ML = 2;    // below this, the pump barely moves
```

Any pump assigned less than **2 ml** is dropped to zero and the remainder is
re-normalized to preserve the total volume. The alternative — asking a stepper
for 0.4 ml — produces a dose dominated by backlash. Total volume is clamped to
20–500 ml, and anything under 50 ml raises a visible accuracy warning rather
than being refused.

This is the point where the software stops being a color problem and starts
being a machine problem.

## The base paint values

```js
const BASES = [
  { key: "C", name: "Cyan Primary (PB15:3+PW6)",     rgb: [4, 39, 95] },
  { key: "M", name: "Magenta Primary (PV19+PR146)",  rgb: [125, 10, 30] },
  { key: "Y", name: "Lemon Yellow (PW6+PY111)",      rgb: [225, 206, 68] },
  { key: "K", name: "Mars Black (PBk7+PBk11)",       rgb: [8, 8, 8] },
  { key: "W", name: "Titanium White (PW6)",          rgb: [222, 224, 213] },
];
```

These are measured masstone values from a white-balanced photograph of real
swatches — not catalogue colors, and not guesses. How they were obtained, and a
later measurement session that improves on them, is in
[calibration.md](calibration.md).

## The interface

- **Custom HSV picker** — a saturation/value box plus a hue slider, built on
  pointer events with `touch-action:none`. The native `<input type="color">` was
  tried first and abandoned: on mobile it opens a clunky OS dialog and behaves
  differently on every platform. Hex and R/G/B fields stay synced to it.
- **Volume** — 20–500 ml.
- **Compute** — target and predicted swatches side by side, the ΔE badge, and a
  per-pump table with millilitres and proportion bars.
- **Send** — starts a 5-second countdown. Cancel within those 5 seconds and
  nothing is transmitted at all. It is the last checkpoint before the machine
  commits real paint, and it costs the firmware nothing.
- The five base paints are listed at the bottom as a standing reminder that the
  predictions are only as good as the calibration behind them.

## Known limits

- **The gamut is small.** Five pigments — one of which is a blue-leaning
  phthalo standing in for cyan — cannot reach vivid turquoise, neon, or highly
  saturated colors. The engine will return its closest reachable match and a
  poor ΔE badge. That is physics, not a bug.
- **The predicted swatch is the model's opinion.** It is as accurate as the
  calibration, which is currently mid-revision.
- **No tinting-strength weighting is applied.** Real paints do not mix in
  proportion to volume — a strong pigment counts for more per millilitre. A
  measured fix for this exists but is not merged; see
  [calibration.md](calibration.md#the-unmerged-improvement-tinting-strength).
