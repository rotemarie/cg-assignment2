# Ray Tracer – Study Notes

These notes go through the ray tracer step by step: the math behind each part, the decisions we made, and where each number comes from. The steps follow "How to Start" in the assignment PDF (page 7).

| Step | Topic | Status |
|---|---|---|
| 1 | Data structures | ✅ |
| 2 | Scene file reader | ✅ |
| 3 | Phase 1 camera: one ray per pixel | ✅ |
| 4 | Ray–sphere intersection (test sphere) | ✅ |
| 5 | Objects from the scene file, plus ray–plane intersection | ✅ |
| 6 | Phong lighting | ✅ |
| 7 | Phase 2: free camera | ✅ |
| 8a | Hard shadows | ✅ |
| 8b | Reflection (mirrors), plus a precision fix for spheres | ✅ |
| 8c | Transparency (glass spheres) | ✅ |
| Bonus | FFT sampling and reconstruction: see [fft_bonus/README.md](fft_bonus/README.md) | ✅ |

> **Change made for the FFT bonus:** the checkerboard square size is now `Plane::checkerSize` (default 0.5), and the constant 0.5 in `(0.5 - x)` is replaced by the square size. With the default, every Part 1 render is pixel-identical to before (verified on scenes 1, 3 and 6).

---

## How to build and run

```
make
cd bin
./main res/scenes/scene1.txt                   # render, save to results/scene1.png, show it in a window
./main res/scenes/scene1.txt --no-window       # render and save only
./main res/scenes/scene1.txt other/name.png    # choose a different output path
./main res/scenes/scene1.txt --phase1          # Phase 1 fixed camera (the default is the Phase 2 free camera)
```

- Run the program from inside `bin`. The scene files and the shader are loaded from `bin/res/`, which the Makefile copies from `src/res/`.
- By default the output is saved to `bin/results/<scene name>.png`. The program creates the folder if needed (`std::filesystem::create_directories`), because stb won't create folders. Note that `bin/` is in `.gitignore`.

---

## File map

| File | What it holds |
|---|---|
| `src/Ray.h` | `Ray`, `HitInfo`, global constants |
| `src/Objects.h/.cpp` | `Material`, `Object` (base), `Sphere`, `Plane` |
| `src/Lights.h/.cpp` | `Light` (base), `DirectionalLight`, `SpotLight` |
| `src/Scene.h/.cpp` | `Scene` struct, `loadScene()`, `printScene()` |
| `src/RayTracer.h/.cpp` | Camera rays, closest-hit search, `trace()`, render loop |
| `src/main.cpp` | Reads the arguments, renders, saves the PNG, shows it in a window |
| `src/res/scenes/` | The 9 given scene files, plus `test_sphere.txt` |

---

## Parameters and where they come from

| Name | Value | Source |
|---|---|---|
| `MAX_DEPTH` | 5 | PDF p.2: "Reflection, up to 5 recursive steps", and the same for transparency. It counts calls to `trace` with the camera ray as the first, which allows **4 reflections** (step 8b). |
| `SPECULAR_COEF` (K_S) | 0.7 | PDF p.6: "K_S – Assume as (0.7, 0.7, 0.7) for all objects" |
| `AIR_INDEX` | 1.0 | PDF p.4: "air has refractive index of 1" |
| `GLASS_INDEX` | 1.5 | PDF p.4: "Use Snell's law with a refractive index of 1.5" |
| `EPSILON` | 1e-4 | **Our choice.** It moves new rays slightly off a surface (see below). |
| Image size | 1000 × 1000 | Matches the reference PNGs |
| Window size | 800 × 800 | Our choice. It's only for display; the PNG is still 1000 × 1000. |
| Background | black (0, 0, 0) | PDF p.3 |
| K_A = K_D | the `c` color | PDF p.6 |
| I_E (emission) | (0, 0, 0) | PDF p.6, so it's left out of the formula |

**Why EPSILON?** Floating-point math isn't exact. If a new ray (a shadow, reflection or refraction ray) starts exactly on a surface, rounding errors can make it "hit" that same surface at a tiny distance. The result is speckled false shadows, often called "shadow acne"; PDF p.4 warns about these spurious shadows. To avoid it, we start such rays a tiny distance off the surface, or ignore hits closer than EPSILON. If speckles show up later, EPSILON is the first thing to adjust.

**What "up to 5 recursive steps" means:** this was resolved in step 8b by comparing with the reference images. It means 5 calls of `trace` in a chain, counting the camera ray, which allows 4 reflections.

---

## Step 1 – Data structures

### `Ray`
```cpp
struct Ray { vec3 origin; vec3 direction; };   // the constructor normalizes direction
```
**Decision: the direction is always normalized.** This gives two benefits:
- `t` is the actual distance along the ray. This matters for shadows: the blocker must be closer than the spotlight, so we compare `t` with the distance to the light.
- The t² coefficient in the sphere quadratic becomes 1 (see step 4).

`ray.at(t)` returns `origin + t * direction`.

### `HitInfo`
The result of "what does this ray hit first?": `hit` (whether anything was hit), `t`, `point`, `normal` (outward, normalized) and `object` (a pointer to the object that was hit).

### `Material`
```cpp
enum class MaterialType { Normal, Reflective, Transparent };   // o / r / t
struct Material { MaterialType type; vec3 color; float shininess; };
```
- **One color only.** The `c` line gives a single color, used as both K_A and K_D (PDF p.6). K_S is the constant 0.7, so it isn't stored.
- **`enum class`** instead of a `char` or an `int`. The code reads clearly (`MaterialType::Reflective`), the compiler rejects invalid values, and it can warn about a missing case in a `switch`. Unlike a plain `enum`, an `enum class` keeps its names scoped and doesn't convert silently to an `int`.

### `Object` with `Sphere` and `Plane` (inheritance)
```cpp
virtual float intersect(const Ray&, float tMin) const = 0;  // smallest t > tMin, or -1 if no hit
virtual vec3  normalAt(vec3 p) const = 0;                    // outward normal
virtual vec3  colorAt(vec3 p) const;                         // default: material.color
```
**Decision: inheritance**, as the PDF suggests ("A Plane is an Object"). The tracer only calls these three functions and never needs to know whether it has a sphere or a plane. `= 0` means every subclass must provide its own version. Part 2 (GLSL) has no inheritance, so spheres and planes will be handled separately there.

- **Sphere normal:** `normalize(P - C)`. The direction from the center to the surface point is the outward normal.
- **Plane normal:** the stored normalized (a, b, c), the same at every point.
- **Plane color:** `Plane::colorAt` returns the checkerboard color (the code is given in the PDF, p.3). Dark squares get 0.5 × the color.

### Plane normalization (done once, in the constructor)
The file gives (a, b, c, d) for the plane ax + by + cz + d = 0, with (a, b, c) not normalized.
We divide everything by L = |(a, b, c)|:

  (a/L)x + (b/L)y + (c/L)z + d/L = 0

Dividing an equation by a nonzero number doesn't change which points satisfy it, so it's the same plane. Now the normal N = (a, b, c)/L has length 1, and d' = d/L.
A useful fact: with a normalized N, |d'| is the plane's distance from the origin.

*Example (scene1):* (0, −0.5, −1, −3.5). L = √1.25 ≈ 1.118, so N ≈ (0, −0.447, −0.894) and d' ≈ −3.1305.

### `Light` with `DirectionalLight` and `SpotLight`
Every light answers one question, `sample(point)`, with a `LightSample`:
- `toLight`: **L**, the normalized direction from the point toward the light
- `distance`: how far away the light is
- `lit`: whether the point is inside the light's cone (always true for directional lights)

This way the shading and shadow code doesn't care which kind of light it has.

**Directional light:** L = −direction, and the distance is infinite.
The file gives the direction the light *travels*, while L must point *toward* where the light comes from. That's why there's a minus sign.

**Spotlight:** L = normalize(position − P), and the distance is |position − P|.
Cone test: the point is lit if the angle between the spotlight's direction and the direction from the light to the point (−L) is smaller than the cutoff angle:

  angle < cutoff  ⟺  cos(angle) > cos(cutoff)  ⟺  dot(−L, spotDir) ≥ cosCutoff

- The dot product of two unit vectors is the cosine of the angle between them.
- The inequality flips because cosine *decreases* as the angle grows from 0° to 180°.
- The file already gives the cutoff as a cosine (the 4th number of `p`), so we never need `acos`.

### `Scene`
The camera values (`eye`, `screenDistance`, `up`, `screenHeight`, `forward`, `screenWidth`), the `ambient` light, and two lists:
```cpp
std::vector<std::unique_ptr<Object>> objects;
std::vector<std::unique_ptr<Light>>  lights;
```
**Why pointers?** A `vector<Object>` can't hold Spheres and Planes. Storing a subclass in a list of base-class values cuts off the subclass's own data ("object slicing"). A pointer to the base class keeps the real object. `unique_ptr` also deletes it automatically when the scene is destroyed.

---

## Step 2 – Scene file reader (`loadScene`)

### File format (PDF p.5)
Each line is a letter followed by 4 numbers.

| Letter | x y z | 4th number |
|---|---|---|
| `e` | camera position | distance to the screen |
| `u` | up vector (V_up) | screen height |
| `f` | forward vector (V_to) | screen width |
| `a` | global ambient I_A (r, g, b) | always 1, ignored |
| `o` / `r` / `t` | normal / reflective / transparent object | > 0 means sphere (radius); ≤ 0 means plane (d) |
| `c` | color for K_A and K_D | shininess n |
| `d` | light direction | 0 = directional, 1 = spotlight |
| `p` | spotlight position | cos(cutoff) |
| `i` | light intensity (r, g, b) | always 1, ignored |

How the lines pair up:
- The i-th `c` belongs to the i-th object (`o`, `r` and `t` counted together, in order).
- The i-th `i` belongs to the i-th `d`.
- The j-th `p` belongs to the j-th **spotlight** (the j-th `d` whose 4th number is 1).

(The PDF text lost some subscripts. "Camera position, and are specified" means "Camera position, **V_up** and **V_to** are specified".)

### Decision: two passes
1. **Collect:** read every line and append its 4 numbers to a list for its letter (objects, colors, directions, positions, intensities). The values from `e`, `u`, `f` and `a` go straight into the scene.
2. **Build:** create the objects and lights, pairing lists by index as described above.

**Why?** With one pass, a `c`, `p` or `i` line can only attach to something already created, so a `p` line that came before its `d` line would break. Two passes only depend on the order *within* each letter. In scene2, for example, all the `c` lines come after all the object lines.

### Checks
The reader stops with an error if:
- the number of objects and `c` lines differs
- the number of `d` and `i` lines differs
- a spotlight has no matching `p` line
- a line doesn't have 4 numbers

It prints a warning for unknown letters and for extra `p` lines. Without these checks, one missing line would quietly give every later object the wrong color.

### Which values each phase uses
- **Phase 1:** only the camera position. The screen is fixed (see step 3).
- **Phase 2:** all of `e`, `u` and `f`.

scene1–6 give the same picture in both phases. scene21, scene41 and scene51 use different camera settings, so they only match their reference images once Phase 2 is done.

---

## Step 3 – Phase 1 camera: one ray per pixel

### Setup (PDF p.2)
- The screen is the 2 × 2 square on the plane z = 0, from (−1, −1, 0) to (1, 1, 0).
  (The PDF says "Left **up** corner (−1, −1, 0)", which is a typo for left **bottom**.)
- The camera is at `e` and looks toward the center of the screen.

### Pixel to point on the screen
For an image N pixels wide and M pixels high:

  pixelWidth = 2 / N,  pixelHeight = 2 / M  (0.002 for 1000 × 1000)

For pixel (i, j), meaning column i and row j **counted from the top**:

  x = −1 + (i + 0.5) · pixelWidth
  y = +1 − (j + 0.5) · pixelHeight
  z = 0

- **x:** start at the left edge and move right by i pixels.
- **y:** start at the **top** edge and move **down**. Image rows count downward, while y in the scene points up.
- **+0.5:** aims at the pixel's *center*. Without it, every ray goes through the pixel's top-left corner. The image would be shifted half a pixel, and the rays would never reach the right or bottom edge.

*4 × 4 example (pixel size 0.5):*
- Pixel (0, 0) → (−0.75, 0.75), the middle of the top-left square ✓
- Pixel (3, 3) → (0.75, −0.75) ✓
- Pixel (1, 2) → (−0.25, −0.25) ✓

### The ray
  origin = e,  direction = normalize(pixelCenter − e)

### Render loop
- Loop over rows `j` (top to bottom), then columns `i` (left to right). Call `trace(primaryRay(i, j), 0)`.
- **Clamp** each channel of the color to [0, 1], then convert it to a byte with `color * 255`, **rounding down**. The PDF's tips (p.8) ask for clamping: adding several lights together can push a channel above 1.
  - *Why round down?* At first we used `color * 255 + 0.5`, which rounds to the nearest value. In step 6, comparing pixels showed we were always 1 above the reference (128 vs 127, because 0.5 · 255 = 127.5). So the reference rounds down, and we switched to match it exactly.
- Store pixel (i, j) at index `(j · width + i) · 3`, one row after another, top row first. That's the layout `stbi_write_png` expects. The last argument to `stbi_write_png` is the number of bytes per row, `width · 3`.

### Showing the image (`showImage` in `main.cpp`)
After saving the PNG, the program reuses the engine's classes to show it:
- one quad covering the whole window, from (−1, −1) to (1, 1)
- the PNG as its texture (`Texture` flips it vertically while loading, so it appears the right way up)
- the existing `basic.shader`, with white vertex colors and an identity MVP matrix, so the image is unchanged

Fixes we needed:
- `SetUniform*` takes non-const references, so the color and matrix are stored in named variables before being passed in.
- The vertex array and index buffer must be **bound before every draw call**. Otherwise OpenGL reports error 1282 (GL_INVALID_OPERATION).

---

## Step 4 – Ray–sphere intersection

### Derivation
- The ray: P(t) = O + tD, with |D| = 1.
- The sphere: all points P with |P − C|² = r².

Put the ray into the sphere equation, and write OC = O − C:

  |OC + tD|² = r²
  (OC + tD)·(OC + tD) = r²
  (D·D)t² + 2(D·OC)t + (OC·OC − r²) = 0

Because D is normalized, D·D = 1:

  t² + 2bt + c = 0,  where b = D·OC and c = |OC|² − r²

The quadratic formula with a = 1 and the linear coefficient 2b:

  t = (−2b ± √(4b² − 4c)) / 2 = −b ± √(b² − c)

(This is the usual "half-b" form. It saves a few multiplications and is slightly more accurate.)

> **Changed in step 8b:** the code no longer computes the discriminant as b² − c. It uses the algebraically identical form **r² − |OC − b·D|²**, because b² − c loses precision when the camera is far away (scene21). See step 8b, "Shadow acne in scene21".

### Cases
| Discriminant b² − c | Meaning |
|---|---|
| < 0 | The ray's line misses the sphere |
| = 0 | The ray just touches the sphere (t0 = t1) |
| > 0 | Two hits: t0 = −b − √ (entering) and t1 = −b + √ (leaving), with t0 < t1 |

Which t to return (the **smallest t greater than tMin**):
- t0 > tMin → **t0**. The sphere is in front of the ray: the normal case.
- t0 ≤ tMin < t1 → **t1**. The ray **starts inside** the sphere. This will matter for refraction rays inside a glass sphere.
- both ≤ tMin → no hit (return −1). The sphere is behind the ray.

**Why tMin instead of 0?** Shadow, reflection and refraction rays start on a surface. Passing tMin = EPSILON skips the false hit at t ≈ 0 caused by rounding errors (see "Why EPSILON?").

### Closest hit (`findClosestHit`)
- Ask every object for its `t`, and keep the smallest positive one.
- Only for that winning object, compute the hit point `ray.at(t)` and its normal. Computing these for every object would be wasted work.

**Why "closest"?** A ray can pass through several objects. The one you see is the nearest one, because it hides the others.

### Test
`res/scenes/test_sphere.txt`: camera at (0, 0, 4), one sphere at (0, 0, −1) with radius 0.5. `trace()` returns **white on any hit**; lighting comes in step 6.

Expected size on screen: the sphere is 5 units from the camera, and the screen is 4 units away. The edge of the sphere is where a ray just touches it, at an angle θ with sin θ = 0.5/5. On the screen:

  radius = 4 · tan θ = 4 · 0.5/√(25 − 0.25) ≈ 0.402 units ≈ 201 px

**Result:** a white disc in the center with a radius of about 201 px ✓. Scene1 also shows its two spheres in the same places as in the reference image ✓. The plane wasn't drawn yet at this point; that came in step 5.

---

## Step 5 – Objects from the scene file, plus ray–plane intersection

The spheres from the scene file already appeared in step 4, because the reader creates them and `findClosestHit` loops over every object. What was missing was `Plane::intersect`.

### Derivation
- The plane: all points P with N·P + d = 0. Here N is the normalized normal and d is the scaled value from step 1.
- The ray: P(t) = O + tD.

Put the ray into the plane equation:

  N·(O + tD) + d = 0
  N·O + t(N·D) + d = 0
  **t = −(N·O + d) / (N·D)**

### Cases
| Condition | Meaning |
|---|---|
| N·D = 0 | The ray is **parallel** to the plane: it never crosses it, and there would be a division by zero. Return no hit. In code we check `|N·D| < 1e-8`, because floats are rarely exactly 0. |
| t ≤ tMin | The plane is **behind** the ray's start. Return no hit. |
| t > tMin | A hit at distance t |

The **sign of N·D** says which side the ray comes from. N·D < 0 means the ray hits the side the normal points toward, and N·D > 0 means it hits the back side. Intersection doesn't care: both count as hits. Shading will care, which is why the normal has to be flipped toward the viewer (see "Things to verify later").

A plane has only one intersection, while a sphere can have two, because the plane equation is *linear* in t and the sphere equation is *quadratic*.

### Decision: show flat colors as a test
Once planes were drawn, "white on any hit" was no longer useful: in scene1 the plane covers the whole background, so the image was almost entirely white. So for this step `trace()` returns `hit.object->colorAt(hit.point)`, the material color, with the checkerboard on planes and no lighting. That shows which object each pixel sees.

### Results (compared with the reference images)
- **scene1:** the cyan checkerboard plane behind the red and purple spheres. The positions and squares match ✓
- **scene3:** five planes forming an open box with a checkerboard back wall, the same as the reference ✓
- **scene4:** five spheres in front of a checkerboard plane; which sphere covers which matches ✓. This confirms that "closest hit" picks the right object.

Only the colors differ from the references, because there's no lighting yet (step 6).

---

## Step 6 – Phong lighting

### The formula (PDF p.6)

  I = I_E + K_A·I_A + Σᵢ [ K_D·(N·Lᵢ) + K_S·(V·Rᵢ)ⁿ ] · Sᵢ · Iᵢ + K_R·I_R

What each term is in this assignment:
- **I_E** (emission) = 0 for every object, so it drops out.
- **K_R·I_R** (the reflected or refracted color) = 0 for normal objects. It's only used for `r` and `t` objects (step 8).
- **Sᵢ** (shadow term) = 1 for now. Shadows come in step 8.

What's left is implemented in `RayTracer::phong`:

  **I = K_A·I_A + Σᵢ [ K_D·(N·Lᵢ) + K_S·(V·Rᵢ)ⁿ ] · Iᵢ**

| Symbol | Meaning | Value in our code |
|---|---|---|
| K_A, K_D | Ambient and diffuse color of the material | `colorAt(point)`: the `c` color, with the checkerboard on planes |
| I_A | Global ambient light | `scene.ambient` (the `a` line) |
| Iᵢ | Intensity of light i | `light->intensity` (the `i` line) |
| K_S | Specular coefficient | `SPECULAR_COEF` = 0.7 |
| n | Shininess | 4th number of `c` |
| N | Surface normal, normalized and facing the viewer | `hit.normal`, flipped if needed |
| Lᵢ | Direction from the point toward light i | `light->sample(point).toLight` |
| V | Direction from the point toward the eye | `−ray.direction` |
| Rᵢ | Lᵢ mirrored around N | `reflect(−Lᵢ, N)` |

Multiplying two colors (`vec3 * vec3`) multiplies them **channel by channel**: (r₁r₂, g₁g₂, b₁b₂). That's how a cyan material (0, 1, 1) under a red light (1, 0, 0) gives black: the material reflects no red.

### What each term means physically
- **Ambient, K_A·I_A:** a constant base light from "everywhere". It's a stand-in for light bouncing between objects, so surfaces facing away from every light aren't completely black.
- **Diffuse, K_D·(N·L):** a matte surface scatters light equally in all directions, so its brightness doesn't depend on where the viewer is. It only depends on how directly the surface faces the light, which is the cosine of the angle between N and L (Lambert's law). A surface facing the light directly gets cos 0° = 1. Light arriving at a grazing angle spreads over more area, so the surface gets less.
- **Specular, K_S·(V·R)ⁿ:** the shiny highlight. The light reflects mostly in the mirror direction R. The closer the viewer is to R, the brighter it looks. A higher n makes the highlight smaller and sharper. The highlight isn't multiplied by the material color, which is why highlights look white-ish or take the light's color: see the pink and orange highlights on the spheres in scene1.

### Decisions

**1. Flip the normal to face the incoming ray.**
```cpp
if (dot(N, ray.direction) > 0) N = -N;
```
- *Why:* a plane has two sides, and the file's normal can point either way. In scene1 the plane's normal (0, −0.5, −1) points *away* from the camera, which sits at z = +4. Without the flip, N·L would be negative for every light, and the plane we see would only get ambient light.
- *How the test works:* the ray direction D points *into* the surface. If N·D > 0, N points the same way as D, which means away from the viewer, so we flip it.
- For spheres seen from outside, the outward normal already faces the viewer, so nothing changes. Later, a ray inside a glass sphere gets the inward normal, which is what we want there.

**2. V = −D.** The ray travels from the eye to the point, so the direction from the point back to the eye is its opposite. It's already normalized, because D is.

**3. Rᵢ = reflect(−Lᵢ, N) = 2(N·Lᵢ)N − Lᵢ.**
- `glm::reflect(I, N)` computes I − 2(N·I)N, where I is a vector going *toward* the surface. Lᵢ points *away* from the surface, toward the light, so we pass −Lᵢ.
- Derivation: split L into a part along N, (N·L)N, and a part along the surface, L − (N·L)N. Mirroring keeps the part along N and flips the part along the surface: R = (N·L)N − (L − (N·L)N) = 2(N·L)N − L.

**4. Skip a light completely when it can't reach the point.** The light is skipped, with no diffuse *and* no specular, when:
- **N·Lᵢ ≤ 0**: the light is behind the surface. Without this check, the diffuse part would be negative and darken the color, and a specular highlight could appear on the unlit side.
- **The point is outside a spotlight's cone**: `sample.lit` is false. The PDF (p.4) treats "outside the cutoff angle" like a shadow. In scene1 you can see the cone's edge as the curved boundary between the cyan and green areas on the plane, and on the purple sphere.

**5. Clamp V·R to 0 before raising it to the power n.** `max(dot(V, R), 0)`. If V and R point more than 90° apart, V·R is negative. A negative number to a non-integer power is undefined (NaN), and to an even power it would wrongly become positive. The highlight should simply be 0 there.

**6. K_A and K_D both come from `colorAt`, so the dark checkerboard squares halve the ambient part too.**
- The PDF text says "in dark squares the **diffuse** component ... has 0.5 coefficient". But the given `checkerboardColor` code returns 0.5 × the color, and that color is used for both K_A and K_D.
- *Checked against the reference:* in scene1, a dark square in the green area is (0, 63, 38) in the reference, which is (0, 0.25, 0.15):
  - ambient and diffuse both halved: 0.5·(0, 1, 1)·(0.1, 0.2, 0.3) + 0.5·(0, 1, 1)·0.6·(0.7, 0.5, 0) = (0, 0.1, 0.15) + (0, 0.15, 0) = **(0, 0.25, 0.15)** ✓
  - only diffuse halved: (0, 0.2, 0.3) + (0, 0.15, 0) = (0, 0.35, 0.3) = (0, 89, 77) ✗

  (0.6 is N·L for the directional light; see the worked example below.) So halving the whole color is correct.

**7. Mirror and glass objects are shaded with Phong for now.** `trace()` calls `phong()` for every object. Step 8 adds the reflected and refracted color for `r` and `t` objects.

### Worked example: scene1, a light square in the green area
- The plane's normal after flipping: N = (0, 0.5, 1)/√1.25 = (0, 0.447, 0.894)
- The directional light travels along (0, 0.5, −1), so L = −dir = (0, −0.5, 1)/√1.25 = (0, −0.447, 0.894)
- N·L = (−0.25 + 1)/1.25 = **0.6**
- Ambient: (0, 1, 1)·(0.1, 0.2, 0.3) = (0, 0.2, 0.3)
- Diffuse: (0, 1, 1)·0.6·(0.7, 0.5, 0) = (0, 0.3, 0)
- The spotlight doesn't reach this area (it's outside the cone), and the specular part is close to 0 from this viewing angle.
- Total ≈ (0, 0.5, 0.3), which is **(0, 127, 76)** in bytes. The reference has (0, 127, 76) ✓

### Results
- All the pixels we sampled in scenes 1, 3 and 4 match the reference **exactly**, on light and dark squares and in the cyan and green areas.
- The remaining differences are about 10% of channels in scenes 1 and 4 and about 1% in scene3. These are the **shadows**, which aren't implemented yet (step 8).

---

## Step 7 – Phase 2: free camera

### What the file gives (PDF p.2, p.5)
- `e`: the eye position, plus the distance to the screen
- `u`: V_up, plus the screen height
- `f`: V_to (forward), plus the screen width

The screen is perpendicular to V_to, `screenDistance` in front of the eye, and turned so that its "up" follows V_up.

### Decision 1: the camera axes (an orthonormal basis)
```cpp
forward = normalize(V_to)
right   = normalize(cross(forward, V_up))
up      = cross(right, forward)
```
- **right:** the cross product of two vectors is perpendicular to both. So right is perpendicular to forward and to V_up, as PDF p.8 says: "The Right vector of the screen will be orthogonal to the Up vector and the Toward vector".
- **Why recompute up?** The file's V_up might not be exactly perpendicular to forward. Using it directly would make the screen slanted and distort the image. `cross(right, forward)` is perpendicular to both by construction, so the three axes are always at 90° to each other.
- **Why no `normalize` on the new up?** The cross product of two perpendicular unit vectors already has length 1, because |a × b| = |a|·|b|·sin 90° = 1.
- **The order of the cross product matters.** cross(a, b) = −cross(b, a). We need right to come out pointing right. Check with the default camera: forward = (0, 0, −1) and V_up = (0, 1, 0) give cross(forward, V_up) = (1, 0, 0), which is +x and points right ✓. The other order would mirror the image left to right.

*Check with scene51:* forward = (0, 1, −1) and V_up = (0, 1, 1).
- cross(forward, V_up) = (1·1 − (−1)·1, (−1)·0 − 0·1, 0·1 − 1·0) = (2, 0, 0), which normalizes to right = (1, 0, 0).
- up = cross(right, forward) = (0, 1, 1)/√2 after normalizing forward. That's already perpendicular to forward, so it's the same as the file's V_up.

### Decision 2: the screen center
  C = eye + screenDistance · forward

### Decision 3: the pixel center (the same idea as Phase 1, generalized)
For pixel (i, j), with the screen w × h and the image N × M:

  x = −w/2 + (i + 0.5) · w/N
  y = +h/2 − (j + 0.5) · h/M
  **P = C + x · right + y · up**

x and y are the pixel's position on the screen measured from its center, in the screen's own axes. Multiplying them by right and up turns that 2D position into a 3D point.

The ray is the same as in Phase 1: origin = eye, direction = normalize(P − eye).

### Decision 4: Phase 1 is a special case of the same code
Instead of two separate functions, the constructor `RayTracer(scene, phase1)` sets up the screen:
- **Phase 1:** C = (0, 0, 0), right = (1, 0, 0), up = (0, 1, 0), w = h = 2. This is exactly the 2 × 2 square at z = 0.
- **Phase 2:** the axes, center and size computed above.

`primaryRay` is then the same formula for both phases. Phase 2 is the default, and `--phase1` selects Phase 1, so both can be demonstrated.

**Why compute the axes once, in the constructor?** They're the same for every pixel. Recomputing them a million times would be wasted work.

### How the camera settings change the picture
- **Distance to the screen vs screen size = field of view.** The half-angle of view is atan((w/2) / distance).
  - scene1: atan(1/4) ≈ 14°.
  - scene21: atan(1/10) ≈ 5.7°. The camera is much farther away *and* the view is narrow, so it's like a zoom lens.
- **Moving the eye** (scene41: y = 1) changes the viewpoint. **Changing forward or up** (scene51) turns the camera.

### Results
- **scene1, 3 and 4:** Phase 2 gives **pixel-identical** images to Phase 1 (mean difference 0.00). For these files the free camera puts the screen at exactly the Phase 1 square: eye at z = d with forward −z means the screen is at z = 0, and w = h = 2.
- **scene41:** the spheres and floor match the reference. The remaining 10% difference is shadows.
- **scene51:** the camera is below the scene, looking up and forward. The spheres are in the same places and have the same stretched (perspective) shapes as in the reference. The floor is a **mirror** (`r`) in this scene, so it's black in the reference (it reflects the black background), while ours is still a lit checkerboard until step 8.
- **scene21:** the two spheres in the center match in position and size. Everything else in the reference is mirror reflections (step 8).

### How steps 6 and 7 differ
They change different things:
- **Step 6 (Phong)** decides **what color** a pixel gets once its ray hits something.
- **Step 7 (camera)** decides **where each ray goes**.

Step 7 only changes the image when the file's camera differs from the fixed Phase 1 screen. In scenes 1–6 it doesn't, so they're identical before and after step 7. Only scene21, scene41 and scene51 have different cameras; they're the Phase 2 test scenes.

### Why scene21 and scene51 still don't match after step 7
Their mismatch isn't caused by the camera. scene51's floor and all 5 of scene21's walls are **mirrors** (`r`). Until reflection is implemented (step 8b), `trace()` shades mirrors with Phong, as if they were normal objects. In the references, scene51's mirror floor reflects the spheres and the black background, and scene21 is a "hall of mirrors" in which the two spheres repeat over and over. The real objects in both scenes are already where the references have them.

---

## Step 8a – Hard shadows

### Idea (PDF p.4)
A point is in shadow for light i if some object lies **between the point and the light**. In that case light i contributes nothing there, so Sᵢ = 0 in the Phong formula and both its diffuse and specular parts are dropped. The ambient part stays, which is why shadows are dark but not black.

To find out, we send a **shadow ray** from the hit point toward the light and check whether it hits anything on the way.

### Decisions

**1. Where the check goes.** It goes in `phong`, inside the loop over the lights, *after* the cheaper checks: the spotlight cone and N·L > 0. If the light can't reach the point anyway, there's no reason to trace a shadow ray.

**2. The shadow ray starts at P + EPSILON·N,** using the **flipped** normal (the one facing the viewer).
- *Why the offset:* starting exactly at P, rounding errors can make the ray hit the surface it starts on at a tiny t. Random pixels would then be wrongly shadowed, which is called "shadow acne". This is the "spurious shadows" the PDF warns about.
- *Why the flipped normal:* it points to the side of the surface we're looking at. We already know N·L > 0, so the light is on that side too, and moving that way never pushes the start point *through* the surface.
- On top of the offset, `intersect` is called with tMin = EPSILON for extra safety.

**3. What counts as blocking: any hit with t < the distance to the light.**
- **Spotlight:** the distance is |position − P|. An object *beyond* the spotlight (t > distance) is behind the light and must not count. This is the PDF's note: "do not consider objects that are behind the spotlight". This works because the ray direction is normalized, so `t` is a real distance and can be compared with the distance to the light (a step 1 decision).
- **Directional light:** the distance is infinite, so any hit blocks the light. The light comes from infinitely far away, so nothing can be "behind" it.

**4. Every object blocks light, including mirrors and glass spheres.** `isShadowed` doesn't look at the material type. *Evidence:* in `scene6.png`, the small blue ellipse at the top edge is the glass ball's shadow from the directional light. Working it out: from the ball's center (−0.4, 0, 0), following the light direction (0, 0.5, −1) reaches the plane at y ≈ 2.33, z ≈ −4.67, which projects to pixel x ≈ 408, right at the top edge where the ellipse is.

**5. `isShadowed` stops at the first blocker.** It returns `true` as soon as *any* object is hit within the distance. A shadow ray only needs a yes or no answer, not the closest object, so `findClosestHit`, which checks every object and keeps the closest, would do extra work.

### Code
```cpp
bool RayTracer::isShadowed(const Ray& shadowRay, float maxDistance) const {
    for (const auto& object : m_Scene.objects) {
        float t = object->intersect(shadowRay, EPSILON);
        if (t > 0 && t < maxDistance) return true;
    }
    return false;
}

// inside phong(), for each light, after the cone and N.L checks:
Ray shadowRay(hit.point + EPSILON * N, L);
if (isShadowed(shadowRay, sample.distance)) continue;   // S_i = 0
```

### Results: all 9 scenes compared with the references

"Off" means the percentage of color channels that differ from the reference by more than 20 out of 255.

| Scene | Objects | Off after step 7 | Off after 8a | What's left |
|---|---|---|---|---|
| scene1 | 3 normal | 10.2% | **1.0%** | edge pixels |
| scene3 | 5 normal | 1.4% | **1.4%** | edge pixels |
| scene4 | 6 normal | 10.3% | **1.7%** | edge pixels |
| scene41 | 6 normal | 10.3% | **7.6%** | edge pixels (many small distant squares) |
| scene6 | 2 normal, 1 transparent | 12.4% | 7.8% | the glass ball (8c) |
| scene2 | 2 normal, 5 mirrors | 56.2% | 38.2% | mirrors (8b) |
| scene21 | 2 normal, 5 mirrors | 50.2% | 38.2% | mirrors (8b) |
| scene5 | 2 normal, 1 mirror | 54.7% | 54.6% | mirror (8b) |
| scene51 | 2 normal, 1 mirror | 38.1% | 38.1% | mirror (8b) |

**Why scene3 didn't change:** its walls only meet at the box's edges and corners, so no wall stands between another wall and a light. There's nothing to cast a shadow. Its remaining 1.4% is edge pixels.

### The remaining differences are 1-pixel edges
We made a difference image: our render dimmed, with every pixel that's off by more than 20 marked in red. In scenes 1, 3, 4 and 41, the red pixels are only **thin 1-pixel lines** along the checkerboard square edges, object outlines and shadow edges. Inside each area the colors match. scene41 has the highest percentage because its many small, distant squares produce many edges.

*Was it the pixel sampling position?* We tested sending the rays through pixel **corners** instead of centers (no +0.5). Every scene got **worse** (for example, scene41 went from 7.6% to 9.2%), so pixel centers are the better choice and we kept them. The remaining edges are most likely tiny floating-point differences: when a pixel sits exactly on a boundary, a very small numerical difference decides which side its ray lands on. PDF p.8 expects this: "Your displayed result may vary from the supplied image in small details".

### How we test from now on
After each step, render **all 9 scenes** and compare each with its reference. Steps can affect scenes we weren't focusing on.

---

## Step 8b – Reflection (mirrors)

### Idea (PDF p.4, p.6)
"Each ray which hits a mirror object breaks symmetrically to the normal. The color of the pixel in a mirror object is calculated according to the breaking ray." For mirrors we **ignore the material** (ambient, diffuse, specular and the `c` color). In the Phong formula, only K_R·I_R is left, with I_R = (1, 1, 1) for `r` objects, so the mirror's color is exactly what the reflected ray sees.

This is where the ray tracer becomes **recursive**: to color a mirror pixel, `trace()` calls itself with a new ray.

### Decisions

**1. In `trace()`, mirrors skip Phong completely** and return `trace(reflectedRay, depth + 1)`. As a result, mirror planes have no checkerboard, no ambient light and no highlight of their own. Everything comes from what they reflect, and where they reflect the black background they look black (scene51's floor).

**2. The reflected direction: R = D − 2(D·N)N**, which is `glm::reflect(D, N)`.
- *Derivation:* split D into a part along N, (D·N)N, and a part along the surface, D − (D·N)N. A mirror keeps the part along the surface and **flips** the part along N: R = (D − (D·N)N) − (D·N)N = D − 2(D·N)N.
- The angle in equals the angle out, and |R| = |D| = 1.
- N is the normal **flipped to face the incoming ray**, the same as in Phong. For R the sign of N doesn't actually matter, since (D·N)N is the same for N and −N, but the start offset in decision 3 needs N on the correct side.
- In step 6 we used `reflect(−L, N)` because L points *away* from the surface. Here D points *toward* it, so we pass D directly.

**3. The new ray starts at P + EPSILON·N.** This is the same reason as for shadow rays: so it doesn't hit the mirror itself at t ≈ 0. N faces the side the ray came from, which is also the side the reflected ray leaves on.

**4. The recursion limit: `if (depth + 1 >= MAX_DEPTH) return black`, with MAX_DEPTH = 5.**
- The camera ray is depth 0, and each reflection adds 1. A mirror hit at depth 4 returns black instead of reflecting again.
- So `trace` is called at most **5 times in a chain**, which is **4 reflections**.
- *Why black?* We have to stop somewhere. Two mirrors facing each other would otherwise reflect forever and the program would never finish. Black is the "no more light" answer, the same as the background.
- *Why 4 reflections and not 5?* "Up to 5 recursive steps" can be read either way, so we let the reference images decide. In scene21, a hall of mirrors where some rays bounce many times:

  | Reflections allowed | scene21 off |
  |---|---|
  | 3 | 4.0% |
  | **4** | **1.15%** |
  | 5 | 2.37% |
  | 6 | 2.37% |

  With 5 reflections, extra sphere reflections appear in the **four corners** that the reference doesn't have. A difference image showed them as solid red areas, and with 4 they disappeared. So the reference counts the camera ray as recursive step 1. scene2 gives the same result for every limit, because its rays don't make long chains of bounces.

### Shadow acne in scene21: a precision bug in the sphere formula
After reflection was added, scene21's center red sphere was covered in **random speckles** that the reference doesn't have.

**Diagnosis.** For a row of the speckled pixels, we printed whether each light was blocked and by which object. The result: the red sphere was **blocking its own light** at tiny distances (t ≈ 0.0003–0.003), every other pixel. This is classic shadow acne: the hit point lands slightly *inside* the sphere, so the shadow ray hits the sphere on its way out. Measuring |P − C| − r showed hit points up to **1.4·10⁻³** off the surface, 14 times our EPSILON.

**Root cause.** In scene21 the camera is about 100 units from the spheres.
- The discriminant b² − c subtracts two numbers that are both about **10,221**. The result is less than 1, so most of the accurate digits cancel. This is called *catastrophic cancellation*.
- Worse, the half-b formula assumes |D| = 1 *exactly*. After float `normalize`, |D|² is actually 1 − 2.4·10⁻⁷. That's tiny, but it's multiplied by c ≈ 10⁴, which shifts the discriminant by about 2.4·10⁻³. Taking the square root then moves t by about 10⁻³.

**What we tried:**

| Fix | Result |
|---|---|
| EPSILON 1e-4 → 1e-3 | ✗ Speckles remain; the error is up to 1.4e-3 |
| Double precision inside `Sphere::intersect` | ✗ Speckles remain; it still assumes \|D\| = 1 exactly |
| Skip an object's own shadow test | Would hide the symptom, but the hit points would still be wrong for reflections and refractions |
| **Robust discriminant r² − \|OC − b·D\|²** | ✓ **Speckles gone**; no other scene changes |

**The fix, in one line of `Sphere::intersect`:**
```cpp
vec3 perp = oc - b * ray.direction;                        // center -> closest point on the ray
float discriminant = radius * radius - glm::dot(perp, perp);
```
*Why it's the same value:* OC − b·D is the vector from the center to the point on the ray closest to it (b·D is OC's part along the ray, and we remove it). By Pythagoras, |OC|² = b² + |OC − bD|², so

  b² − c = b² − (|OC|² − r²) = r² − (|OC|² − b²) = **r² − |OC − bD|²**

*Why it's accurate:* |OC − bD| is the distance from the center to the ray, which is less than r ≈ 1 whenever the ray hits. Squaring and subtracting small numbers loses almost nothing, and the |D| ≈ 1 error is no longer multiplied by 10⁴. This is the method recommended in *Ray Tracing Gems*, chapter 7 ("Precision Improvements for Ray/Sphere Intersection").

After the fix, the debug output showed light L2 reaching every one of those pixels, and the center sphere looked smooth like the reference.

### Results: all 9 scenes

| Scene | Objects | Off after 8a | Off after 8b |
|---|---|---|---|
| scene1 | 3 normal | 1.0% | 1.0% |
| scene2 | 2 normal, 5 mirrors | 38.2% | **0.5%** |
| scene21 | 2 normal, 5 mirrors | 38.2% | **1.1%** |
| scene3 | 5 normal | 1.4% | 1.4% |
| scene4 | 6 normal | 1.7% | 1.7% |
| scene41 | 6 normal | 7.6% | 7.6% (edge pixels, see 8a) |
| scene5 | 2 normal, 1 mirror | 54.6% | **0.2%** |
| scene51 | 2 normal, 1 mirror | 38.1% | **0.1%** |
| scene6 | 2 normal, 1 transparent | 7.8% | 7.8% (glass, step 8c) |

### Where to see the effect of 8b
Reflection only changes scenes that contain mirrors (`r`). Compare `results/sceneX_step8a.png` with `results/sceneX_step8b.png`:
- **scene5:** the background plane is a mirror. It changes from a lit cyan checkerboard to black, with the red and purple spheres reflected in it.
- **scene51:** the same scene seen from below. The floor becomes black, with the spheres reflected underneath them.
- **scene2:** all 5 walls of the box are mirrors. Instead of checkerboard walls, you see the spheres reflected in them, and reflections of those reflections.
- **scene21:** the hall of mirrors. The two spheres repeat in a grid. The center red sphere is smooth thanks to the precision fix, and the corners are dark thanks to the 4-reflection limit.

---

## Step 8c – Transparency (glass spheres)

### Idea (PDF p.4)
"Use Snell's law with a refractive index of 1.5 to determine the direction of the light rays that intersect with the sphere (air has refractive index of 1). For the transparent objects, ignore the material parameter ... and use the color from the refracted light."

A ray that hits a glass sphere **bends twice**: once when it enters (air → glass) and once when it leaves (glass → air). Then it continues into the scene. As with mirrors, the color is only what that bent ray sees.

### Snell's law
  n₁ · sin θ₁ = n₂ · sin θ₂

θ₁ and θ₂ are the angles between the ray and the normal, before and after the surface.
- **Air → glass** (n₁ = 1, n₂ = 1.5): sin θ₂ = sin θ₁ / 1.5, which is smaller. The ray bends **toward** the normal.
- **Glass → air** (n₁ = 1.5, n₂ = 1): sin θ₂ = 1.5 · sin θ₁, which is larger. The ray bends **away** from the normal.

**`glm::refract(I, N, η)`** with η = n₁/n₂ computes the refracted direction. I is the incoming direction (normalized), and N is the normal **facing the incoming ray**:

  k = 1 − η²·(1 − (N·I)²)
  if k < 0: return the zero vector (total internal reflection)
  else: T = η·I − (η·(N·I) + √k)·N

*Where it comes from:* split I into a part along N and a part along the surface. Snell's law says the part along the surface is scaled by η. The part along N is then whatever gives T length 1. Here k = cos² θ₂ = 1 − sin² θ₂ = 1 − η² sin² θ₁ = 1 − η²(1 − cos² θ₁). If k < 0, no angle θ₂ satisfies Snell's law, and the light is totally reflected instead.

### The algorithm (in `trace()`, for `t` spheres)
1. **Enter.** At hit point P with outward normal N, the camera is outside, so N already faces the ray.
   T₁ = refract(D, N, 1/1.5)
2. **Travel inside.** Start the inner ray at **P − EPSILON·N**, slightly *inside* the sphere, along T₁. Its exit point is the **far** intersection with the same sphere, `intersectFar` (t₁ = −b + √disc).
3. **Leave.** At the exit point P₂ with outward normal N₂, the ray is *inside*, so the normal facing it is **−N₂**.
   T₂ = refract(T₁, −N₂, 1.5/1)
4. **Continue.** `trace(Ray(P₂ + EPSILON·N₂, T₂), depth + 1)`, starting slightly *outside*.

### Decisions
**1. Ignore the material (no Phong)**, the same as for mirrors. The `c` line of a `t` object is ignored (PDF p.5), which is why the glass ball in scene6 is no longer red.

**2. Always take the far intersection for the exit point (PDF tip, p.8).** The inner ray starts right at the entry point. Because of rounding, the near root t₀ can be a tiny positive number (the entry point itself) instead of about 0. `intersect()` would return that tiny t₀, and the "exit" would be the entry. So we added `Sphere::intersectFar`, which always returns t₁.

**3. Where each ray starts.** The inner ray starts at P − EPSILON·N, **inside**, and the outgoing ray starts at P₂ + EPSILON·N₂, **outside**. Each is pushed toward the side it travels on, so it can't immediately hit the surface it just crossed.

**4. Flip the normal at the exit.** `refract` needs the normal facing the incoming ray. Inside the sphere the ray travels outward, so the facing normal is −N₂. With +N₂, the formula would give a wrong direction.

**5. The depth goes up once per sphere, after leaving it** (PDF p.4: "raise the recursive count after the ray gets out of the sphere"). The whole pass through the sphere (enter, inside, exit) counts as **one** recursive step. The same limit as mirrors applies: `depth + 1 >= MAX_DEPTH` returns black.

**6. Total internal reflection can't happen here,** but it's handled anyway. For a sphere, the entry and exit angles are equal, because the inner path is a chord and its two ends make equal angles with the radii (an isosceles triangle). So at the exit, sin θ = sin θ_entry_inside = sin θ₁ / 1.5, and 1.5 · sin θ = sin θ₁ ≤ 1. The ray always gets out. As a safety net, if `refract` returns a zero vector, we return black.

**7. Only spheres.** The PDF says "Transparency (Spheres Only)". A `t` plane falls through to Phong. The check is `dynamic_cast<const Sphere*>(hit.object)`, which is non-null only for spheres. No scene has a glass plane.

**8. No objects inside the glass.** The PDF says we may assume no other object intersects or sits inside a transparent sphere. So the inner ray only needs to be tested against its own sphere, not the whole scene.

### What you see in scene6
- **The checkerboard through the ball, upside down and magnified,** with tiny squares near the rim. A glass ball works like a strong lens: rays from the top of the ball come out heading down, so the image is flipped.
- **The purple sphere at the left edge of the ball,** seen through it.
- **The glass ball's shadow** on the plane (from step 8a; every object blocks light) and the small blue ellipse at the top of the image.

### Results: all 9 scenes

| Scene | Off after 8b | Off after 8c |
|---|---|---|
| scene6 | 7.8% | **1.9%** |
| all others | unchanged | unchanged (no glass) |

The difference image for scene6 shows the remaining pixels are, again, 1-pixel edges: checkerboard square edges, shadow edges and object outlines. Inside the ball they're denser, because the lens squeezes many tiny squares (and so many edges) into a small area near the rim.

---

## Things to verify later
- ~~**Normals facing the viewer**~~: resolved in step 6 (decision 1).
- ~~**Checkerboard and ambient**~~: resolved in step 6 (decision 6). The ambient part is halved too.
- ~~**Shadows from transparent spheres**~~: resolved in step 8a (decision 4). Every object blocks light.
