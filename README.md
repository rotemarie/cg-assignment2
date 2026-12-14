# Computer Graphics Assignment 2: Ray Tracing

This repository contains all parts of the assignment:

| Part | What | Where |
|---|---|---|
| **Part 1** | Ray tracer in C++, inside the course's BasicOpenGL engine | `src/` (+ results in [`part1_results/`](part1_results/)) |
| **Bonus 1** | Checkerboard: sampling, FFT and reconstruction | [`fft_bonus/`](fft_bonus/) |
| **Part 2** | Real-time ray tracer in a GLSL fragment shader (WebGL2) | [`part2_shader/`](part2_shader/) |
| **Bonus 2** | Shader shadows, reflection and refraction  | [`part2_shader/shaders/raytracer.frag`](part2_shader/shaders/raytracer.frag) |

The engine's original README is in [`ENGINE_README.md`](ENGINE_README.md).

---

## Changes to the engine (summary for the graders)

Compared with the course template ([OfirGiladBGU/BasicOpenGL](https://github.com/OfirGiladBGU/BasicOpenGL)). The engine's own classes (`Shader`, `Texture`, `VertexArray`, `VertexBuffer`, `IndexBuffer`, `Camera`, `Debugger`) are **unchanged**; I only use them.

### Modified files
| File | Change |
|---|---|
| `src/main.cpp` | `main()` was rewritten:<ul><li>reads the command line (`[scene.txt] [output.png] [--no-window] [--phase1]`)</li><li>loads the scene (`loadScene`), renders it with `RayTracer::render` (1000 × 1000) and saves it with `stbi_write_png` (by default to `results/<scene>.png`)</li></ul>New function `showImage(path)`, which replaces the template's demo loop: it shows the PNG in an 800 × 800 window as the texture of a full-screen quad, using the engine's `Texture`, `Shader`, `VertexArray` and `IndexBuffer`. The changes inside it:<ul><li>the quad's vertices cover the whole screen (±1), with white vertex colors</li><li>the MVP is the identity</li><li>there is no depth test and no `Camera`</li></ul> |
| `Makefile` | A new `fft` target that builds `bin/fft` (the FFT bonus) from `fft_bonus/*.cpp` plus the ray tracer's sources, without OpenGL, linked with FFTW. The existing targets are unchanged; the new `src/*.cpp` files are picked up by the template's wildcard |
| `.gitignore` | Ignores `.DS_Store` and my local study notes |
| `README.md` | This file. The template's README moved to `ENGINE_README.md` |

### New files: Part 1 (`src/`)
| File | Classes / functions |
|---|---|
| `Ray.h` | `struct Ray` (`origin`, normalized `direction`, `at(t)`), `struct HitInfo` (`hit`, `t`, `point`, `normal`, `object`), and the constants `EPSILON`, `MAX_DEPTH`, `SPECULAR_COEF`, `AIR_INDEX`, `GLASS_INDEX` |
| `Objects.h/.cpp` | `enum class MaterialType {Normal, Reflective, Transparent}`, `struct Material` (color, shininess)<br>`class Object` (abstract): `intersect(ray, tMin)`, `normalAt(p)`, `colorAt(p)`<br>`class Sphere`: `intersect` (stable discriminant), `normalAt`, `intersectFar(ray)` (the exit point for glass)<br>`class Plane`: `intersect`, `normalAt`, `colorAt` (checkerboard), `static checkerSize` |
| `Lights.h/.cpp` | `struct LightSample` (`lit`, `toLight`, `distance`)<br>`class Light` (abstract): `sample(point)`<br>`class DirectionalLight` and `class SpotLight` (`position`, `direction`, `cosCutoff`): each implements `sample` |
| `Scene.h/.cpp` | `struct Scene` (camera, ambient, objects, lights)<br>`loadScene(path, scene)`: parses the file in two passes (first collect the lines by tag, then pair them by order: the i-th `c` with the i-th `o/r/t`, the i-th `i` with the i-th `d`, and the j-th `p` with the j-th spotlight; the counts are checked)<br>`printScene` (for debugging) |
| `RayTracer.h/.cpp` | `class RayTracer`:<ul><li>the constructor builds the camera basis (Phase 1 or 2)</li><li>`primaryRay(i, j)`</li><li>`findClosestHit(ray)`</li><li>`isShadowed(shadowRay, maxDistance)`</li><li>`phong(ray, hit)`</li><li>`trace(ray, depth)` (the recursion for mirrors and glass)</li><li>`render(width, height)`</li></ul> |
| `res/scenes/*.txt` | The assignment's 9 scene files |
| `part1_results/*.png` | My renders of the 9 scenes |

### New files: Bonus 1 (`fft_bonus/`)
| File | Functions |
|---|---|
| `fft_main.cpp` | `main` (the whole experiment and `report.txt`), `renderGray`, `sampleAndReconstruct` |
| `Spectrum.h/.cpp` | `toGray`, `computeSpectrum` (FFTW r2c), `findMaxFrequency` (the 1% threshold), `saveSpectrumImage`, `saveGray`, `upsampleZeroPad`, `upsampleBilinear`, `rmse` |
| `scenes/checker_facing.txt` | The checkerboard scene |

### Part 2 (`part2_shader/`)
Copied from [yachilT/WebGL-Raytracer](https://github.com/yachilT/WebGL-Raytracer). The JavaScript is unchanged; **only `shaders/raytracer.frag` was changed:**

| Function | Status |
|---|---|
| `scaleUV` | Implemented (was a stub) |
| `intersectScene` | Implemented; now returns `HitInfo` instead of `int` |
| `calcColor` | Implemented: the loop for reflection and refraction, ending with Phong |
| `intersectSphere`, `sphereFar`, `intersectPlane` | New: ray–sphere (near and far root) and ray–plane |
| `lightDir`, `phong`, `isShadowed` | New: light direction and spotlight cone, Phong, shadow ray |
| `main` | Uses `HitInfo` (it was `int`) |
| `struct HitInfo` | Added the fields `bool hit` and `int sphereIndex` |
| constants | Added `EPSILON`, `INF`, `SKY_COLOR`, `AMBIENT`, `K_S`, `AIR_INDEX`, `GLASS_INDEX` |

---

## Part 1: C++ ray tracer

### Files I added or changed
| File | Contents |
|---|---|
| [`src/Ray.h`](src/Ray.h) | `Ray`, `HitInfo`, constants (`EPSILON = 1e-4`, `MAX_DEPTH = 5`, `K_S = 0.7`, refractive indices 1 and 1.5) |
| [`src/Objects.h`](src/Objects.h) / [`.cpp`](src/Objects.cpp) | `Material` (normal / reflective / transparent), the `Object` base class, `Sphere` and `Plane` (intersection, normal, checkerboard color) |
| [`src/Lights.h`](src/Lights.h) / [`.cpp`](src/Lights.cpp) | `DirectionalLight` and `SpotLight`: the direction to the light and the cone test |
| [`src/Scene.h`](src/Scene.h) / [`.cpp`](src/Scene.cpp) | The scene file parser (`e u f a o/r/t c d p i`) |
| [`src/RayTracer.h`](src/RayTracer.h) / [`.cpp`](src/RayTracer.cpp) | Camera rays, closest hit, Phong, shadows, recursive `trace` (reflection and refraction), rendering |
| [`src/main.cpp`](src/main.cpp) | Changed: runs the ray tracer, saves the PNG, and shows it in the engine's window (a textured full-screen quad) |
| `src/res/scenes/*.txt` | The 9 scene files from the assignment |

### How to run
```
make                          # builds bin/main and copies src/res into bin/
cd bin
./main res/scenes/scene1.txt  # writes results/scene1.png and opens a window showing it
# ./main [scene.txt] [output.png] [--no-window] [--phase1]
```

### The math, in short
- **Camera rays (Phase 2):**
  - The basis: `forward = normalize(f)`, `right = normalize(forward × up)`, `up' = right × forward`. Recomputing up makes the basis orthonormal even if the file's up isn't.
  - The screen is centered at `eye + d·forward`.
  - Each ray goes from the eye through a pixel's **center**: `x = −w/2 + (i + 0.5)·w/W`, `y = h/2 − (j + 0.5)·h/H`.
  - Phase 1 is the same, with a 2×2 screen at z = 0.
- **Ray–sphere** (with `oc = O − C` and unit `D`):
  - `t = −b ± √disc`, where `b = oc·D`.
  - The discriminant is computed in the stable form `disc = r² − |oc − b·D|²`, which equals `b² − (|oc|² − r²)` but avoids subtracting two nearly equal numbers. The textbook form caused shadow acne (speckles) in scene21.
- **Ray–plane** `N·X + d = 0`: `t = −(N·O + d) / (N·D)`.
- **Phong:**
  ```
  I = K_A·I_A + Σ_i [ K_D·(N·L_i) + K_S·(V·R_i)^n ] · S_i · I_i
  ```
  - `K_A = K_D` = the object color (the checkerboard on planes), `K_S = 0.7`, `R_i = reflect(−L_i, N)`.
  - The normal is flipped to face the ray.
- **Spotlight:** a point is lit only if `dot(−L, spotDir) ≥ cutoff`, where the cutoff is the cosine of the cone angle.
- **Shadows:** `S_i = 0` if a ray from `P + ε·N` toward light *i* hits an object closer than the light.
- **Reflection:**
  - `R = D − 2(D·N)N`, traced recursively. The material is ignored (I_R = 1).
  - At most 5 calls to `trace` in a chain (the camera ray plus 4 reflections), which matches the reference images.
- **Transparency (spheres):**
  - Snell's law `n₁ sin θ₁ = n₂ sin θ₂` with glass 1.5 and air 1 (`glm::refract`): η = 1/1.5 going in.
  - The exit point is the **far** intersection with the same sphere (as the PDF's tip says); the ray refracts out with η = 1.5 and normal −N.
  - The whole pass through the sphere counts as one recursive step.
- **Color output:** each channel is clamped to [0, 1] and converted to bytes by truncation, which matches the reference images exactly. Rounding made every channel 1 too high.

### Results (1000 × 1000)
"Off" = the share of color channels that differ from the reference image by more than 20 (out of 255).

| | | |
|:-:|:-:|:-:|
| <img src="part1_results/scene1.png" width="230"><br>**scene1** – spheres, plane, spotlight · off 1.0% | <img src="part1_results/scene2.png" width="230"><br>**scene2** – 5 mirror planes · off 0.5% | <img src="part1_results/scene21.png" width="230"><br>**scene21** – scene2, other camera · off 1.1% |
| <img src="part1_results/scene3.png" width="230"><br>**scene3** – 3 spotlights · off 1.4% | <img src="part1_results/scene4.png" width="230"><br>**scene4** – 6 spheres · off 1.7% | <img src="part1_results/scene41.png" width="230"><br>**scene41** – scene4, other camera · off 7.6% |
| <img src="part1_results/scene5.png" width="230"><br>**scene5** – mirror plane · off 0.2% | <img src="part1_results/scene51.png" width="230"><br>**scene51** – scene5, other camera · off 0.1% | <img src="part1_results/scene6.png" width="230"><br>**scene6** – glass sphere · off 1.9% |

The remaining differences are **thin 1-pixel lines** along checker edges, object outlines and shadow edges. Inside each area the colors match. A pixel lying exactly on a boundary can land on either side, depending on tiny floating-point differences (the PDF allows small differences).
- scene41 is highest because its many small, distant squares contain many edges.
- Aiming rays at pixel corners instead of centers made every scene worse (for example scene41: 9.2%), so I kept pixel centers.

---

## Bonus 1: Ray tracing, sampling and reconstruction (FFT)

**What I did:** a checkerboard plane facing the camera (squares of size S = 0.5 and 0.25):
- Rendered at 2048² and transformed with `fftw_plan_dft_r2c_2d`.
- `f_max` = the highest frequency whose magnitude is at least **1%** of the strongest non-DC frequency. The Nyquist rate is `2·f_max` rays per axis.
- Rendered again at ¼, ½, 1 and 2 × Nyquist, then reconstructed back to 2048² with **zero-padding** (ideal sinc) and **bilinear** interpolation. Each reconstruction is compared to the 2048² render by RMSE.

| Checker | Brightest spectrum points | f_max | Nyquist rate | RMSE at Nyquist (zero-pad / bilinear) |
|---|---|---|---|---|
| S = 0.5 (4 squares across) | (±2, ±2) | 202 | 404 × 404 | 0.0376 / **0.0173** |
| S = 0.25 (8 squares across) | (±4, ±4) | 428 | 856 × 856 | 0.0300 / **0.0171** |

<img src="fft_bonus/results/checker_s0.5/reference.png" width="200"> <img src="fft_bonus/results/checker_s0.5/reference_spectrum_zoom.png" width="200"> <img src="fft_bonus/results/checker_s0.5/reference_spectrum_zoom_log.png" width="200">

*The S = 0.5 board, the center of its spectrum, and the same spectrum on a log scale (which also shows the odd harmonics).*

**Conclusions:**
- The spectrum's few bright points give the number of color transitions. Halving the squares doubles their distance from the center.
- Below Nyquist, the image aliases and the error grows.
- A checkerboard has sharp edges, so it isn't band-limited, and the error never reaches 0.
- Bilinear beats zero-padding at every rate, because zero-padding causes Gibbs ringing.

Full tables, images and the run commands: **[`fft_bonus/README.md`](fft_bonus/README.md)**.

---

## Part 2: GLSL fragment-shader ray tracer (+ Bonus 2)

**Run:** `cd part2_shader && python3 -m http.server 8080`, then open http://127.0.0.1:8080/. Only the shader was changed; the JavaScript and the demo scene are the starter's.

**The math, in short:**
- **`scaleUV`:**
  - `p = 2·uv − 1`, then `p.x *= width/height`, so pixels are square.
  - The ray is `normalize(forward + p.x·right + p.y·up)`: a screen at distance 1, which gives a 90° vertical field of view.
- **`intersectScene`:**
  - The same sphere test as Part 1, with the stable discriminant.
  - The plane is given as a point and a normal: `t = (P₀ − O)·N / (D·N)`.
  - The loops have a fixed bound (`MAX_SPHERES`) and `break` at `uNumSpheres`, because GLSL ES needs constant loop bounds.
  - Returns a `HitInfo` struct.
- **`calcColor`:** Phong as in Part 1, with an ambient of 0.1 × the color, `K_S = 0.7`, and n = the light's shininess. Directional light if `cutoff ≤ 0`, otherwise a spotlight cone test.
- **Bonus – shadows:** `isShadowed` sends a ray from `P + ε·N` toward each light and returns at the first blocker.
- **Bonus – reflection and refraction:** a loop replaces the recursion.
  - Mirrors and glass add no color of their own, so the pixel's color is what the *last* ray of the chain sees. Each iteration only replaces the ray.
  - **Mirror:** `reflect(D, N)`.
  - **Glass sphere:** refract in (η = 1/1.5), jump to the far intersection (`sphereFar`), refract out (η = 1.5). This counts as one step, as in Part 1.
  - At most 5 steps.

<img src="part2_shader/screenshots/demo_start.jpg" width="420"> <img src="part2_shader/screenshots/glass_sphere.jpg" width="420">

*Left: the starting view. The pools of light come from the three spotlights; the red sphere casts a shadow; the green sphere on the right is a mirror. Right: the glass sphere (off-screen at the start, at x = −30). The lit scene behind it appears upside down, like a crystal ball.*

Details and where to see each feature: **[`part2_shader/README.md`](part2_shader/README.md)**.
