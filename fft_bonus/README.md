# FFT Bonus – Ray Tracing, Sampling and Reconstruction

The 10-point bonus of Assignment 2 (PDF p.8): ray trace a checkerboard, find its highest frequency with an FFT, ray trace it again at the Nyquist rate, and compare.

For the full theory, every decision and its reasoning, see **[FFT_NOTES.md](FFT_NOTES.md)**.

## How to run
```
brew install fftw     # once (macOS); on Linux: sudo apt install libfftw3-dev
make                  # the main ray tracer (also copies res/ into bin/)
make fft              # builds bin/fft
cd bin
./fft ../fft_bonus/scenes/checker_facing.txt                  # checker size 0.5
./fft ../fft_bonus/scenes/checker_facing.txt --checker 0.25   # checker size 0.25
# options: --ref R (reference resolution, default 2048), --threshold T (default 0.01 = 1%)
```
The output goes to `bin/results/fft/<scene>_s<size>/`. A curated copy of the results below is in [`results/`](results/).

## What the program does
1. **Ray trace** a checkerboard plane that faces the camera directly, at a high reference resolution (2048 × 2048, one ray per pixel).
2. **FFT** the image with FFTW (`fftw_plan_dft_r2c_2d`).
3. **f_max** is the highest frequency, per axis, whose strength is at least **1%** of the strongest non-DC frequency. The **Nyquist rate** is then **2 · f_max rays** per axis.
4. **Ray trace again** at the Nyquist rate, and also below it (½ and ¼) and above it (2×).
5. **FFT** each of those renders.
6. **Compare:** the spectra, and the error (RMSE) after reconstructing each render back to 2048² with **zero-padding** (ideal sinc) and with **bilinear** interpolation.

| File | Role |
|---|---|
| [`fft_main.cpp`](fft_main.cpp) | Runs steps 1–6 and writes `report.txt` |
| [`Spectrum.h`](Spectrum.h) / [`Spectrum.cpp`](Spectrum.cpp) | FFT, f_max, spectrum images, reconstruction, RMSE |
| [`scenes/checker_facing.txt`](scenes/checker_facing.txt) | The scene: a plane facing the camera, lit by ambient light only, white material |
| [`FFT_NOTES.md`](FFT_NOTES.md) | Detailed notes |

---

## Final results

### Reading the spectrum
The spectrum images show frequency 0 in the **center**, with the average brightness (DC) removed. Each bright point is a wave in the image. Its **distance from the center** is how many times that wave repeats across the image.

The four brightest points sit at **(±k₀, ±k₀)**, where k₀ = 1/S is the number of light/dark *pairs* across the image. That gives **2·k₀ squares** across, and **2·k₀ − 1 color transitions** in each row. The much fainter points further out are the odd harmonics (3k₀, 5k₀, …) produced by the squares' sharp edges.

### Checker size 0.5: 4 squares across, 3 transitions

<table>
<tr><th>Ray-traced reference (2048²)</th><th>Spectrum (center, linear)</th><th>Spectrum (center, log)</th></tr>
<tr>
<td><img src="results/checker_s0.5/reference.png" width="250"></td>
<td><img src="results/checker_s0.5/reference_spectrum_zoom.png" width="250"></td>
<td><img src="results/checker_s0.5/reference_spectrum_zoom_log.png" width="250"></td>
</tr>
</table>

The 4 points are at **(±2, ±2)**: 2 light/dark pairs across the image, which is 4 squares and 3 transitions. The log view also shows the weaker harmonics as a grid at (odd·2, odd·2).

```
f_max: 202 cycles per image (both axes) = 101 · k0  ->  Nyquist rate: 404 x 404 rays
```

<table>
<tr><th></th><th>Rays</th><th>Render</th><th>Spectrum (center, linear)</th><th>RMSE zero-pad</th><th>RMSE bilinear</th></tr>
<tr><td>¼ Nyquist</td><td>101² = 10,201</td><td><img src="results/checker_s0.5/below_quarter_101x101.png" width="120"></td><td><img src="results/checker_s0.5/below_quarter_101x101_spectrum_zoom.png" width="120"></td><td>0.0787</td><td>0.0555</td></tr>
<tr><td>½ Nyquist</td><td>202² = 40,804</td><td></td><td><img src="results/checker_s0.5/below_half_202x202_spectrum_zoom.png" width="120"></td><td>0.0566</td><td>0.0430</td></tr>
<tr><td><b>Nyquist</b></td><td><b>404² = 163,216</b></td><td><img src="results/checker_s0.5/nyquist_404x404.png" width="120"></td><td><img src="results/checker_s0.5/nyquist_404x404_spectrum_zoom.png" width="120"></td><td>0.0376</td><td><b>0.0173</b></td></tr>
<tr><td>2× Nyquist</td><td>808² = 652,864</td><td></td><td><img src="results/checker_s0.5/above_double_808x808_spectrum_zoom.png" width="120"></td><td>0.0224</td><td>0.0116</td></tr>
</table>

### Checker size 0.25: 8 squares across, 7 transitions

<table>
<tr><th>Ray-traced reference (2048²)</th><th>Spectrum (center, linear)</th><th>Spectrum (center, log)</th></tr>
<tr>
<td><img src="results/checker_s0.25/reference.png" width="250"></td>
<td><img src="results/checker_s0.25/reference_spectrum_zoom.png" width="250"></td>
<td><img src="results/checker_s0.25/reference_spectrum_zoom_log.png" width="250"></td>
</tr>
</table>

The 4 points move out to **(±4, ±4)**, **twice as far** from the center. Halving the square size doubles the number of transitions, and the frequency doubles with it.

```
f_max: 428 cycles per image (both axes) = 107 · k0  ->  Nyquist rate: 856 x 856 rays
```

| | Rays | RMSE zero-pad | RMSE bilinear |
|---|---|---|---|
| ¼ Nyquist | 214² = 45,796 | 0.0750 | 0.0555 |
| ½ Nyquist | 428² = 183,184 | 0.0453 | 0.0422 |
| **Nyquist** | **856² = 732,736** | 0.0300 | **0.0171** |
| 2× Nyquist | 1712² = 2,930,944 | 0.0103 | 0.0048 |

### Reconstruction: zero-padding vs bilinear
Center crops (256 × 256 of 2048²) of the Nyquist-rate render (404²), reconstructed back to full size:

<table>
<tr><th>Zero-padding (ideal sinc)</th><th>Bilinear</th></tr>
<tr>
<td><img src="results/checker_s0.5/nyquist_404x404_recon_zeropad_crop.png" width="256"></td>
<td><img src="results/checker_s0.5/nyquist_404x404_recon_bilinear_crop.png" width="256"></td>
</tr>
</table>

Zero-padding covers the squares in a faint **ripple pattern** (the Gibbs phenomenon), while bilinear only softens the edges slightly.

---

## Conclusions
1. **The FFT shows the board's structure directly.** A few bright points near the center, at (±k₀, ±k₀), give the number of color transitions. Smaller squares push the points further out.
2. **The measured f_max matches the theory exactly.** A checkerboard is a product of two square waves, whose harmonics fall off as 1/m. For the sampled reference, the last harmonic above the 1% threshold is m = 101 (S = 0.5) or m = 107 (S = 0.25), giving f_max = 202 and 428 cycles. The calculation is in the notes.
3. **Below the Nyquist rate the image aliases.** In the spectrum, energy appears between the points, because harmonics above the new Nyquist limit fold back into wrong frequencies. The reconstruction error also grows.
4. **A checkerboard is never perfectly sampled.** Its sharp edges contain frequencies all the way up (it isn't band-limited), so even at the Nyquist rate the error isn't 0, and it keeps falling at 2×. The 1% threshold decides how much aliasing we accept.
5. **Bilinear beats zero-padding at every rate.** Zero-padding is the ideal reconstruction only for **band-limited** signals. For a pattern with hard edges, it produces Gibbs ringing over the whole image, while bilinear's error stays at the edges.
6. **A tilted plane doesn't have a single Nyquist rate.** Toward the horizon the squares shrink without limit. We tried it and documented why it fails at the end of [FFT_NOTES.md](FFT_NOTES.md). The bonus uses the facing board.
