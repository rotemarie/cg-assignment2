# FFT Bonus – Ray Tracing, Sampling and Reconstruction

These are the detailed notes for the 10-point bonus (PDF p.8): theory, decisions and analysis. For the overview and final results, see [README.md](README.md). The main ray tracer's notes are in `../RAYTRACER_NOTES.md`.

> Define a checkerboard scene only (no spheres). Adjust the checkerboard size.
> 1. Raytrace the scene. 2. Compute the FFT of the resulting image (FFTW, `fftw_plan_dft_r2c_2d`).
> 3. Define the max sampling rate based on FFT max frequency (Nyquist). 4. Raytrace scene at given sampling rate.
> 5. Compute the FFT of the resulting image. 6. Compare.

---

## How to build and run

```
brew install fftw          # once (macOS); on Linux: sudo apt install libfftw3-dev
make                       # the main ray tracer (also copies res/ into bin/)
make fft                   # builds bin/fft
cd bin
./fft ../fft_bonus/scenes/checker_facing.txt                  # checker size 0.5 (default)
./fft ../fft_bonus/scenes/checker_facing.txt --checker 0.25   # smaller squares
# options: --ref R (reference resolution, default 2048), --threshold T (default 0.01 = 1%)
```
The output goes to `bin/results/fft/<scene>_s<checker size>/`: every render, its spectrum (`_spectrum.png`, plus the enlarged center `_spectrum_zoom.png` and `_spectrum_zoom_log.png`), both reconstructions, and `report.txt`. A curated copy of the final results is in `fft_bonus/results/` (`bin/` is not in git).

### Files
| File | What it does |
|---|---|
| `fft_bonus/fft_main.cpp` | Runs the whole experiment (steps 1–6) and writes the report |
| `fft_bonus/Spectrum.h/.cpp` | FFT with FFTW, finding f_max, spectrum images, the two reconstruction methods, RMSE |
| `fft_bonus/scenes/checker_facing.txt` | A plane facing the camera directly |
| `fft_bonus/results/` | The final results (curated copy) shown in the README |
| `Makefile`, target `fft` | Builds `bin/fft` from `fft_bonus/*.cpp` plus the ray tracer's sources (no OpenGL), linked with FFTW |

**Why a separate program?** The main ray tracer (`make`) shouldn't need FFTW installed. `make fft` reuses `Scene`, `Objects`, `Lights` and `RayTracer` unchanged, and adds the FFT code on top.

---

## Theory

### Each ray is a sample
The camera sees a continuous pattern: the checkerboard projected onto the screen. Each ray measures that pattern at **one point**, the pixel center. An image of N × N pixels is therefore N × N **samples** of a continuous 2D signal.

### Frequency and the FFT
Any image can be written as a sum of 2D waves (sines and cosines) of different frequencies. The **2D discrete Fourier transform** gives the strength (magnitude) of each wave. FFTW's `fftw_plan_dft_r2c_2d` computes it fast (the FFT).
- Frequencies are measured in **cycles per image**: kx is the number of times the wave repeats across the width.
- "r2c" means real input to complex output. For a real image, F(−kx, −ky) is the complex conjugate of F(kx, ky), so half of the spectrum is redundant. FFTW only stores kx = 0 … W/2, which gives a result of H × (W/2 + 1).
- F(0, 0), called **DC**, is the sum of all pixels: the average brightness, not a wave.

### The Nyquist–Shannon sampling theorem
A signal whose highest frequency is f_max can be captured exactly by sampling at **more than 2 · f_max** samples per unit.
- In our units: to capture k_max cycles across the image, you need **N ≥ 2 · k_max rays** across it.
- **Aliasing:** frequencies above N/2 aren't lost. They "fold back" and appear as false lower frequencies, which you see as moiré patterns or jagged edges.

### The checkerboard's spectrum
One row of the checkerboard is a **square wave**, alternating light and dark every S units. Its period is 2S, so the fundamental frequency is f₀ = 1/(2S) cycles per unit. On our 2-unit screen that's **k₀ = 1/S cycles per image**.

A square wave is a sum of odd harmonics: (4/π)·[sin(f₀) + sin(3f₀)/3 + sin(5f₀)/5 + …]. The 2D checkerboard is the product of a square wave in x and one in y. So its spectrum has peaks at **(m·k₀, n·k₀) with m and n odd**, with strength proportional to **1/(m·n)**.

**Key point:** the strengths fall off only as 1/m and never reach zero. **A checkerboard isn't band-limited**: its sharp edges contain frequencies all the way up. So no sampling rate is truly "enough", and "f_max" has to be defined with a **threshold**.

---

## Decisions

**1. Separate program and folder (`fft_bonus/`, `make fft`).** See above.

**2. Adjustable checker size, `--checker S`.** The assignment's code had `scaleParameter = 0.5` written directly in `Plane::colorAt`. It's now `Plane::checkerSize`, a static member defaulting to 0.5. We also replaced the constant in `(0.5 - x)` with `(scaleParameter - x)`.
- *Why:* for x < 0 the code computes floor((0.5 − x)/S). With S ≠ 0.5, the square just left of x = 0 would get the same parity as the one just right of it, making one double-width square.
- With S = 0.5 the code is unchanged, so **Part 1's renders are identical**.

**3. The test scenes.** There's no lighting, only ambient light (1, 1, 1), and the material is white. The image is then exactly the checker pattern: 1.0 for light squares and 0.5 for dark ones. Shading would add slow changes in brightness that aren't part of the checker's frequencies.
- **Facing** (`checker_facing.txt`): the plane z = 0, which is exactly the Phase 1 screen (eye at z = 4, distance 4, 2 × 2). The pattern has no perspective, so the spectrum shows clean, separate points.
- *Why only a facing board?* We also tried a plane tilted toward the horizon (see "What we tried: a tilted plane" at the end). Its frequency has no upper limit, so a single Nyquist rate can't be defined. The bonus is about the facing board.

**4. Grayscale.** The FFT runs on luminance, 0.299R + 0.587G + 0.114B. With a white material all channels are equal, so nothing is lost.

**5. Reference resolution 2048 × 2048.** The reference can only show frequencies up to its own Nyquist limit, 1024 cycles. f_max must be well below that, or the reference itself is already aliased. The program prints a warning if f_max reaches that limit.

**6. Threshold: 1% of the strongest non-DC peak.** f_max per axis is the largest |kx| (or |ky|) with magnitude ≥ 1% of the strongest non-DC component. DC is excluded because it's the average brightness, about 4·10⁶ here, and would make every wave look negligible.

**7. The Nyquist rate per axis:** Nx = 2·kx_max and Ny = 2·ky_max rays.

**8. What we compare.** Four sampling rates, each rendered with one ray per pixel:
- **Nyquist** (2·f_max)
- **double** (above Nyquist)
- **half** and **quarter** (below Nyquist)

For each one: (a) its spectrum, and (b) reconstruction back to 2048² and the **RMSE** (root-mean-square error) against the reference, in brightness units from 0 to 1.

**9. Two reconstruction methods (we try both):**
- **Zero-padding in the frequency domain (ideal, or "sinc", reconstruction).** Take the low-resolution image's FFT, place it at the center of a larger, all-zero spectrum, and transform back. Sampling theory says this is the *perfect* reconstruction **if the signal is band-limited**: it adds no new frequencies. In the spatial domain it's interpolation with a sinc function.
  - The exact Nyquist bin of an even-sized image (±N/2, which is a single bin) is dropped, because it's unclear whether it belongs to +N/2 or −N/2.
  - FFTW doesn't normalize, so we divide by the number of low-resolution samples (w·h).
- **Bilinear interpolation.** Each output pixel blends the 4 nearest low-resolution samples, weighted by distance. It's simple and local.

**10. Spectrum images.** The goal is to see **a few separate points around the center**, whose positions show the board's frequency, which is its number of color transitions. Frequency 0 is moved to the center ("fftshift"), +ky points up, and the negative kx half is rebuilt from the conjugate symmetry (|F(−k)| = |F(k)|).
- **Linear scale**, normalized by the strongest non-DC point. Our first version used log(1 + |F|), which made every weak harmonic almost as bright as the main peaks: a whole grid instead of a few points. The log version is still saved (`_zoom_log.png`) because it shows the harmonics, which explain f_max.
- **DC is removed** (set to 0). It's the average brightness, not a transition, and it's far stronger than everything else. Our very first version scaled the brightness by DC, and the image came out completely black.
- **`_zoom.png`** shows only frequencies −20 … 20, each bin drawn as a block of pixels. In the full 2048² spectrum, the points sit only 2–4 bins from the center and merge into one blob. In the full image (`_spectrum.png`), each bin is drawn as a small dot (a max filter), so isolated points stay visible without moving.

**How the points relate to the board.** The four brightest points sit at (±k₀, ±k₀), where k₀ = 1/S is the number of light/dark *pairs* across the image. So:
- squares across the image = 2·k₀
- color transitions inside one row = 2·k₀ − 1

For S = 0.5: points at ±2, 4 squares, 3 transitions. For S = 0.25: points at ±4, 8 squares, 7 transitions. **Halving the square size doubles the distance of the points from the center.**

---

## Results

### Facing plane, S = 0.5 (k₀ = 2 cycles per image)
```
f_max: 202 cycles per image (both axes) = 101 · k₀  →  Nyquist rate 404 × 404 rays
```
| Sampling | Rays | RMSE zero-pad | RMSE bilinear |
|---|---|---|---|
| quarter, 101² | 10,201 | 0.0787 | 0.0555 |
| half, 202² | 40,804 | 0.0566 | 0.0430 |
| **Nyquist, 404²** | 163,216 | 0.0376 | **0.0173** |
| double, 808² | 652,864 | 0.0224 | 0.0116 |

**Is f_max = 101·k₀ correct?** For an ideal square wave, the m-th harmonic has 1/m of the fundamental's strength, so a 1% threshold would keep m ≤ 99 (odd). The reference is *sampled*, though, with a period of P = 1024 pixels. For a sampled square wave the ratio is sin(π/P) / sin(πm/P), which is slightly *more* than 1/m:
- m = 101: 0.01006, just above 1%
- m = 103: 0.00987, just below

So the theory predicts exactly m = 101, which is f_max = 202 ✓.

**Spectra (`_spectrum_zoom.png`):**
- **Reference:** 4 bright points at (±2, ±2) around the center, plus much fainter points at the odd harmonics (±6, ±10, …). In the log view (`_zoom_log.png`) they form a clean grid at (odd·2, odd·2): exactly the predicted product of two square waves.
- **Nyquist (404²):** the same picture. The points are in the right places with the right strengths.
- **Quarter (101²):** the 4 main points are still in place, but faint energy appears **between** the points along the rows and columns (clearly visible as streaks in the log view). Two things cause this:
  - **aliasing:** harmonics above 50 cycles fold back to wrong positions
  - **leakage:** the period is now 50.5 pixels, which doesn't fit the image a whole number of times, so the energy spreads across neighboring bins

### Facing plane, S = 0.25 (k₀ = 4)
```
f_max: 428 cycles per image  →  Nyquist rate 856 × 856 rays
```
| Sampling | RMSE zero-pad | RMSE bilinear |
|---|---|---|
| quarter, 214² | 0.0750 | 0.0555 |
| half, 428² | 0.0453 | 0.0422 |
| **Nyquist, 856²** | 0.0300 | **0.0171** |
| double, 1712² | 0.0103 | 0.0048 |

Halving the square size doubles k₀, so the Nyquist rate roughly doubles per axis (404 → 856). f_max = 428 = 107·k₀ rather than 101·k₀: with P = 512 pixels, the sampled harmonics fall off a little more slowly than with P = 1024.

### Zero-padding vs bilinear: bilinear wins every time
This surprised us, because zero-padding is the "ideal" reconstruction. The reason is the condition on the theorem: zero-padding is perfect **only for band-limited signals**, and a checkerboard isn't one.
- Zero-padding keeps every frequency up to the low-resolution Nyquist limit at full strength, and cuts off everything above it sharply. Cutting off a square wave's harmonics causes the **Gibbs phenomenon**: ripples next to every edge that overshoot by about 9% and fade slowly. In the reconstructions, the light and dark squares are covered in a faint **ripple pattern**.
  - The aliased harmonics (already folded into the low-resolution image) are reproduced faithfully too.
  - The method also assumes the image **repeats periodically**, so a mismatch between opposite borders adds ringing there.
- Bilinear only blurs each edge over about one low-resolution pixel. It produces no ripples, and its error stays at the edges. The squares' interiors are reproduced exactly.

So for a pattern with sharp edges, a **local, non-ringing** reconstruction does better than the "ideal" one. Zero-padding would win on a smooth, band-limited image.

### Sampling "at Nyquist" doesn't make the error zero
At the Nyquist rate (defined with the 1% threshold), the RMSE is about 0.017, not 0, and it keeps falling at double the rate. This is the non-band-limited point again: harmonics below 1% still exist above f_max and alias. A stricter threshold gives a higher f_max and a higher rate. The 1% threshold is a choice about how much aliasing energy to accept.

---

## What we tried: a tilted plane (not part of the final results)
The scene was the same as `checker_facing.txt` but with the plane `o 0.0 -1.0 -0.25 -1.0` (−y − 0.25z − 1 = 0): a floor rising slowly away from the camera, with its horizon at the top edge of the image. The scene file was removed once we limited the bonus to the facing board.
```
f_max: 313 × 304 cycles per image  →  Nyquist rate 626 × 608 rays
```
| Sampling | RMSE zero-pad | RMSE bilinear |
|---|---|---|
| quarter, 156 × 152 | 0.1741 | 0.1249 |
| half, 313 × 304 | 0.1407 | 0.1107 |
| **Nyquist, 626 × 608** | 0.1093 | **0.0872** |
| double, 1252 × 1216 | 0.0898 | 0.0758 |

**Uniform Nyquist sampling can't handle the tilted plane:**
- **The frequency has no upper limit.** Toward the horizon the squares shrink to zero size, so the local frequency grows without bound. Even the 2048² **reference has moiré near the top**: it is aliased too.
- **The spectrum is a continuous smear,** not peaks. Perspective stretches the pattern by a different amount at every height, which spreads it over a whole range of frequencies.
- **The global 1% threshold misses the horizon.** The high-frequency region covers only a thin strip at the top, so its share of the total spectrum stays below 1%. f_max ≈ 310 really describes the *lower* part of the image.
- **The errors are about 5 times higher than for the facing plane,** and they're dominated by the horizon strip. There, both our renders and the reference are aliased, so they disagree almost randomly.

We decided to keep the bonus to the **facing board**, where f_max and the Nyquist rate are well defined. A tilted plane would need *adaptive* sampling: an FFT per region, with more rays per pixel near the horizon, and averaging them as a low-pass filter. That's outside the scope of the bonus.
