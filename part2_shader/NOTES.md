# Part 2 – Study Notes (GLSL Ray Tracer)

These notes cover each step of the fragment-shader ray tracer in `shaders/raytracer.frag`: the math, the decisions we made, and the parameters we chose. Part 1's notes, which explain most of the math, are in `../RAYTRACER_NOTES.md`. This file focuses on what is different on the GPU.

## How the shader runs (background)

- `quad.vert` draws two triangles covering the whole screen and passes `vUV`, a value in [0,1]² that is interpolated across the quad.
- The fragment shader runs **once per pixel, in parallel**. Each run gets `vUV` at that pixel's **center**, so there is no "+0.5" here as there was in Part 1. The rasterizer already samples at pixel centers.
- The scene arrives as **uniforms** that `main.js` sets every frame: `cam`, `uSpheres[16]`, `uNumSpheres`, `uLights[4]`, `uNumLights`, `uPlane` and `uTime`.
- **GLSL has no recursion.** Any recursive algorithm (reflection, refraction) has to be written as a loop (see step 5).

## Parameters

| Parameter | Value | Why |
|---|---|---|
| Ambient | `vec3(0.1)` × object color (constant in the shader) | The starter code has no ambient uniform. 0.1 is the usual small value, so unlit areas are dark but not black |
| K_S | 0.7 | Same as Part 1 |
| Phong exponent n | `light.shininess` | The starter's `Light` struct carries the shininess |
| MAX_DEPTH | 5 (given in the starter) | Same as Part 1 |
| EPSILON | 1e-4 | Same as Part 1: the smallest t that counts as a hit (avoids self-intersection) |
| Sky color | `vec3(0.05, 0.08, 0.2)` (dark blue) | Our choice: a miss is easy to tell apart from a black object or shadow |

---

## Step 1 – `scaleUV`: from pixel to ray

### Goal
Turn the pixel's `vUV ∈ [0,1]²` into screen-plane coordinates `p`, so that `main()` can build the ray

```
rayDir = normalize(cam.forward + p.x·cam.right + p.y·cam.up)
```

### Math
1. **From [0,1] to [−1,1]:** `p = uv·2 − 1`. The image center (uv = 0.5) becomes p = 0, which is the ray straight along `forward`.
2. **Aspect ratio:** the canvas is wider than it is tall (for example 1440×778). Without a correction, a range of [−1,1] in x and in y would squeeze the wider axis into the same angle, and spheres would look like stretched ellipses. We multiply **x** by `aspect = width/height`:
   - y stays in [−1,1]
   - x covers [−aspect, aspect]
   - every pixel is then a square in the screen plane
3. **What this means for the camera (the field of view):**
   - The screen plane is at distance 1 along `forward` (the coefficient of `cam.forward` is 1).
   - Its half-height is 1, so the vertical FOV is 2·atan(1/1) = **90°**.
   - The horizontal FOV is 2·atan(aspect).

This is the same idea as Part 1's screen, where the eye is at z = 4 and a 2×2 screen is at z = 0. Here the camera basis (forward, right, up) comes from `camera.js` (it is orthonormal, built from a quaternion), so we don't build it ourselves as we did in Part 1.

### Code
```glsl
vec2 scaleUV(vec2 uv) {
    vec2 p = uv * 2.0 - 1.0;
    float aspect = float(uResolution.x) / float(uResolution.y);
    p.x *= aspect;
    return p;
}
```

### Test
In `main()`, we temporarily output `color = rayDir * 0.5 + 0.5`, which maps each component of the direction from [−1,1] to [0,1]. The result in Chrome had no shader errors and ran at about 47 FPS:

- **Red** increases to the right, because `rayDir.x` grows with p.x.
- **Green** increases upward.
- **The center** is a light blue-violet, about (0.5, 0.5, 1.0). The camera looks along +z, so the center ray is (0,0,1).
- **The corners:** the top-left is cyan and the bottom-right is magenta. The gradient is smooth and symmetric, with no stretching.

**Status:** done. This test output is replaced in step 2.

---

## Step 2 – `intersectScene`: closest hit and flat colors

### Decisions
- **`HitInfo` from the starter, with one added field, `bool hit`.** Without it, a miss can't be told apart from a hit; `t < 0` as a miss marker was the alternative. The other fields:
  - `rayOrigin` and `rayDir`: kept for later steps (the view vector, the secondary rays)
  - `t`, `hitPoint`, `normal`, `baseColor`, `type`
  - `inside`: 1 if the ray started inside the sphere
- **The sky is dark blue,** so a miss is easy to see.
- **The normal always faces the ray** (flipped if N·D > 0), as in Part 1. Lighting then works from either side of the plane and from inside a sphere.

### Sphere: the robust quadratic (as in Part 1)
The ray is O + tD with |D| = 1, the sphere has center C and radius r, and oc = O − C:

```
|oc + tD|² = r²   →   t² + 2bt + (|oc|² − r²) = 0,   b = oc·D
t = −b ± √disc,   disc = b² − (|oc|² − r²)
```
Computing `b² − |oc|² + r²` directly subtracts two large, nearly equal numbers, which loses float precision (the cause of the shadow acne in Part 1). The same value written in a stable form:

```
disc = r² − |oc − b·D|²
```
`oc − b·D` is the vector from the sphere's center to the point on the ray closest to it. The formula is just Pythagoras.

- If disc < 0, the ray misses.
- Otherwise, try the near root `t = −b − √disc`. If it is ≤ EPSILON (the sphere is behind us or we are inside it), try the far root `−b + √disc` and set `inside = true`.

The outward normal is `normalize(P − C)`.

### Plane: point + normal
The starter gives the plane as a point P₀ and a normal N, not Part 1's (a, b, c, d). In this form:
```
(O + tD − P₀)·N = 0   →   t = (P₀ − O)·N / (D·N)
```
- If `|D·N| < 1e-6`, the ray is parallel to the plane: a miss.
- Only `t > EPSILON` counts.
- `baseColor = checkerboardColor(uPlane.color, P)`, the starter's function, with squares 2 units wide in x and z. One square is the plane's color, the other half that color.
- The plane is always diffuse.

(This is equivalent to Part 1's form: d = −N·P₀.)

### Closest hit
- **The loop bound:** GLSL ES requires loop bounds it knows when compiling. We loop `i < MAX_SPHERES` (16) and `break` when `i >= uNumSpheres`.
- **Choosing the hit:** keep the smallest t among the spheres, then compare it with the plane.
- The winner fills in `HitInfo`. For the winning sphere, `uSpheres[best]` is read once after the loop (GLSL ES 3.00 allows a dynamic index into a uniform array).

### `calcColor` (temporary)
A miss returns `SKY_COLOR`; a hit returns `baseColor`. Step 3 replaces this with Phong lighting.

### Test result
Chrome, no shader errors:
- the red sphere in the center, blue on the left, green on the right
- the checkerboard plane (olive and dark olive) reaching to the horizon
- the dark-blue sky

The edges are flat, with no shading yet. The refractive sphere at x = −30 is outside the view at the start.

The checkerboard aliases (shimmers) near the horizon. This is expected with one ray per pixel: the squares there are smaller than a pixel. It is the same Nyquist effect as in the FFT bonus.

**Status:** done.

---

## Step 3 – `calcColor`: Phong lighting

### Formula (the same model as Part 1)
```
I = 0.1·K_D  +  Σ_lights [ K_D·(N·L) + K_S·(V·R)^n ] · I_light
```

| Symbol | In the shader |
|---|---|
| K_D | `hit.baseColor` (the checkerboard is already applied on the plane) |
| N | `hit.normal`, already flipped to face the ray (step 2) |
| V | `−hit.rayDir`, the direction toward the viewer |
| L | the direction from the point toward the light (see below) |
| R | `reflect(−L, N)` = −L + 2(N·L)N: L mirrored around N |
| K_S | 0.7 |
| n | `light.shininess`: the starter sets it per **light** (40, 16, 64), not per object |
| I_light | `light.color` |

### Light types (`lightDir`)
- **Directional** (`cutoff ≤ 0`, the JS default is −1): `L = −normalize(direction)`, the same everywhere.
- **Spotlight** (`cutoff > 0`): `L = normalize(position − P)`. The point is lit only if the ray from the light to P is inside the cone:
  ```
  dot(−L, normalize(direction)) ≥ cutoff
  ```
  - The cutoff is a **cosine**: the demo uses 0.9, so the cone's half-angle is acos(0.9) ≈ 25.8°.
  - The demo's spotlights are at y = 10 pointing down, 12 units above the floor (y = −2). The pool of light on the floor has radius 12·tan(25.8°) ≈ 5.8.

### Decisions
- **Skips:** a light adds nothing if P is outside its cone, or if N·L ≤ 0 (the light is behind the surface).
- **Clamps:**
  - `V·R` is clamped at 0 before `pow`, as in Part 1. Also, `pow` of a negative base is undefined in GLSL.
  - The final color is clamped to [0,1]. The first demo light's color is (0.8, 0.3, **6.0**), an "HDR" value, so overlapping pools saturate to white.
- **No distance falloff,** as in Part 1.
- **Every sphere type gets Phong for now.** Step 5 adds reflection and refraction.
- **No shadows yet:** step 4 adds the shadow ray inside the light loop (marked with a comment).
- The constants `AMBIENT = vec3(0.1)` and `K_S = 0.7` are at the top of the shader.

### Test result
Chrome, no shader errors, about 50 FPS:
- three pools of light on the floor (purple, cyan and orange). The demo starts **paused**; press **P** and `main.js` rotates the lights around the y axis and the spheres bob up and down
- where they overlap, the colors add and saturate to white
- the red sphere has a purple specular highlight on top. That light is at (0, 10, 4), right above the sphere (0, 0, 4).
- the parts of the spheres outside the cones show only the 0.1 ambient, so they are dark
- the floor under the red sphere is still lit, because there are no shadows yet (step 4)

**Status:** done.

---

## Step 4 – Shadows (bonus)

### Idea
A light contributes at P only if nothing lies between P and that light. For each light that passes the cone test and the N·L test, we cast a **shadow ray** from P toward the light. If it hits anything closer than the light, that light adds neither diffuse nor specular at P. Ambient always stays.

### Shadow ray
```
origin  = P + EPSILON·N        (N faces the light side, because N·L > 0)
dir     = L
maxDist = |light.position − P|  spotlight: blockers behind the light don't count
        = INF                    directional light: the light is infinitely far away
```
**Why the EPSILON offset:** P was computed with float rounding and can land slightly *below* the surface. A ray starting there hits the surface itself at t ≈ 0. That causes **shadow acne**: random black speckles. We push the origin out along the normal, and the intersection functions also ignore t ≤ EPSILON. This is the same fix as Part 1, with the same EPSILON = 1e-4, and it works together with the robust sphere discriminant from step 2.

### `isShadowed(origin, L, maxDist)`
- **An any-hit query:** it returns `true` at the **first** blocker with `0 < t < maxDist`. It doesn't need the closest one, and it doesn't build a `HitInfo`. That's why it doesn't reuse `intersectScene`.
- It reuses `intersectSphere` and `intersectPlane`, with the same loop pattern (`MAX_SPHERES` with a `break`).

### Decisions
- **Every object casts a shadow, including the glass sphere** (as in Part 1). Light that passes through glass would need colored or soft shadows (caustics), which go beyond the assignment.
- **A shadow cancels only that light:** the other lights can still light the point. This is why the floor shows partial shadows, colored by whichever lights still reach it.

### Test result
Chrome, no shader errors, **60 FPS** once loaded. The counter showed 6 FPS in the first second, while the shader was compiling.
- A shadow under the red sphere sits inside the pools of light. It has colored edges where only one or two of the three spotlights are blocked (for example the green patch right under the sphere: the purple light above the sphere is blocked, but the cyan and orange ones still reach it).
- The shadows move with the lights when the animation runs (P).
- The lit tops of the spheres are the same as in step 3.

**Status:** done.

---

## Step 5 – Reflection and refraction as a loop (bonus)

### From recursion to a loop
In Part 1, `trace(ray, depth)` called itself for mirrors and glass. GLSL has no recursion, and the PDF asks for "an iterative version of the recursion". The key observation: **mirrors and glass add no color of their own.** The PDF says to ignore their material and use I_R = (1,1,1). So the recursion is a *tail call*: the pixel's color is just the color the last ray of the chain sees. Nothing needs to be accumulated on the way back, so the loop only replaces the ray:

```
hit = intersectScene(camera ray)            (done in main)
for depth = 0 .. MAX_DEPTH-1:                (calcColor)
    miss                → return SKY
    diffuse             → return phong(hit)  (the chain ends here)
    depth+1 ≥ MAX_DEPTH → return black       (the limit, as in Part 1)
    mirror              → new ray = reflection
    glass sphere        → new ray = the ray leaving the sphere
    hit = intersectScene(new ray)
```
This keeps the starter's API: `main` calls `intersectScene` and passes the result to `calcColor`, which holds the loop.

### The depth limit (the same as Part 1)
The camera ray is step 0. A mirror or glass hit at `depth + 1 ≥ MAX_DEPTH` returns black, which allows up to **4** mirror or glass steps. In Part 1, this is the choice that matched the reference images (see `../RAYTRACER_NOTES.md`).

### Mirror
```
R = D − 2(D·N)N = reflect(D, N)        new ray: (P + ε·N, R)
```
N already faces the incoming ray, and the origin is pushed out along N so the new ray doesn't hit the mirror itself.

### Glass sphere – how we count steps (option (b), from the PDF)
We considered two ways:
- **(a)** Treat each glass surface as one step (in = 1, out = 1).
- **(b)** Refract in, jump to the far side of the sphere and refract out, all in **one** step.

**We chose (b) because the PDF requires it.** Part 1's Transparency section says to raise the recursive count *after the ray gets out of the sphere*. Its tips say to always take the further intersection point inside the sphere. Part 2 asks for the same "up to 5 recursive steps".

With (b), the glass step is:
```
1. In  (air → glass):  η = n₁/n₂ = 1/1.5
       rdIn = refract(D, N, 1/1.5)              N faces the incoming ray (outward)
       pIn  = P − ε·N                           just inside the surface
2. Exit point: t₂ = sphereFar(s, pIn, rdIn)     the FAR root of the quadratic
       P₂ = pIn + t₂·rdIn,   N₂ = normalize(P₂ − C)   (outward)
3. Out (glass → air):  η = 1.5/1
       rd = refract(rdIn, −N₂, 1.5)             the normal must face the incoming ray, so −N₂
       ro = P₂ + ε·N₂                           just outside the sphere
```

### Snell's law and `refract`
- Snell's law: n₁ sin θ₁ = n₂ sin θ₂.
- GLSL's `refract(I, N, η)`, with η = n₁/n₂, I and N unit vectors, and N facing against I:
  ```
  k = 1 − η²(1 − (N·I)²)
  k < 0 → returns 0 (total internal reflection)
  else  → T = η·I − (η(N·I) + √k)·N
  ```
  Part 1 uses `glm::refract`, which is the same formula.

### Why the far root
Inside the sphere, the near root is the entry point itself. Because of rounding, it can come out as a tiny positive t instead of 0. `sphereFar` always takes `−b + √disc`, which is the PDF's tip. It uses the same robust discriminant as `intersectSphere`.

### No total internal reflection on the way out
Inside a sphere, the entry and exit points are both at distance r from the center, so the inner ray makes the same angle θ₂ with the normal at both points (an isosceles triangle). Leaving, sin θ_out = 1.5·sin θ₂ = sin θ₁ ≤ 1, so `refract` never returns 0 here and no TIR branch is needed.

### `HitInfo.sphereIndex` (new field)
The glass step needs to know *which* sphere was hit, to find the far intersection with it. `intersectScene` stores the index into `uSpheres`, or −1 for the plane or a miss.

### Assumptions (from the PDF)
- Transparency is for spheres only; the plane is always diffuse in the starter.
- No other object is inside or intersects a glass sphere, which is why we can jump straight to the far side.

### Test result
Chrome, no shader errors, about 60 FPS.
- **Mirror (green sphere):** reflects the red sphere and the lit floor.
- **Glass:** in the demo it's at x = −30, off-screen. For the test, we moved it from the browser console to (−1.2, 0.3, 0.5) with radius 1.3 (`spheres[3]`), unpaused for 0.3 s so `updateSpheres` sends the new uniforms, then reloaded to restore it. The files are unchanged.
  - The view through it is **upside down**, the classic crystal-ball effect: the lit floor appears in its upper half, the dark sky in its lower half, and the red sphere behind it shows as a flipped sliver on the left edge.
  - It still casts a (full) shadow and appears in the mirror sphere.

**Status:** done. All the required features and all three bonus features (shadows, reflection, refraction) are implemented.
