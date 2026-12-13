# Part 2 – Fragment Shader Ray Tracer (WebGL2)

A real-time ray tracer that runs in the browser: the fragment shader `shaders/raytracer.frag` runs once per pixel and traces that pixel's ray through the scene.

The starter code comes from **https://github.com/yachilT/WebGL-Raytracer** (commit `c376776`), linked in the assignment PDF (p.9). Our work is in **`shaders/raytracer.frag`**: the functions `scaleUV`, `intersectScene` and `calcColor`, plus helper functions. The JavaScript files are unchanged.

## How to run
```
cd part2_shader
python3 -m http.server 8080
```
Then open http://127.0.0.1:8080/ in a browser that supports WebGL2 (Chrome, Firefox, Safari).

**Controls:** click the canvas to capture the mouse, then:
- move: **W A S D**
- up / down: **Space** / **Shift**
- look around: the mouse
- start / stop the animation: **P**

## What is implemented

| Feature | Where (in `shaders/raytracer.frag`) |
|---|---|
| Pixel → ray, aspect-ratio corrected | `scaleUV` |
| Ray–sphere and ray–plane intersection, closest hit, checkerboard plane | `intersectSphere`, `intersectPlane`, `intersectScene` (returns `HitInfo`) |
| Phong lighting (ambient + diffuse + specular), directional lights and spotlights | `lightDir`, `phong`, `calcColor` |

## Bonus (10 pts): shadows, reflection, refraction – implemented

| Bonus feature | Where | How |
|---|---|---|
| **Hard shadows** | `isShadowed`, called in `phong` | For each light, a shadow ray goes from P + ε·N toward the light. If any object is closer than the light, that light adds no diffuse or specular light (ambient stays) |
| **Reflection** (mirror spheres, type 1) | the loop in `calcColor` | `reflect(D, N)`; the recursion is written as a loop, up to 5 steps |
| **Refraction** (glass spheres, type 2) | the loop in `calcColor` + `sphereFar` | Snell's law with η = 1/1.5 going in and 1.5 coming out. The ray jumps to the far intersection inside the sphere, and the whole pass counts as one recursive step (as in the PDF) |

GLSL has no recursion, so `calcColor` follows the ray in a loop: mirrors and glass replace the ray with the reflected or refracted one, until a diffuse object, a miss or the depth limit ends it. The derivations are in [NOTES.md](NOTES.md) (steps 4–5).

### Where to see the bonus in the demo scene (`main.js` is the starter's scene, unchanged)
- **Shadows:** under the red sphere, inside the pools of light on the floor. Press **P** to start the animation and watch them move with the rotating spotlights.
- **Reflection:** the green sphere on the right is a mirror. It shows the red sphere and the lit floor.
- **Refraction:** the glass sphere is at x = −30, **off-screen at start**. Click the canvas and turn the camera about 90° **left** (or walk left with **A**) to find it. Through it, the scene appears upside down, like a crystal ball.

## Files
| File | Role |
|---|---|
| `index.html` | The page: a canvas and the scripts |
| `main.js` | Defines the scene (spheres, plane, lights), sends it to the shader as uniforms, draws a full-screen quad each frame |
| `camera.js`, `light.js`, `sphere.js`, `plane.js` | The scene's JavaScript classes |
| `shaders/quad.vert` | Vertex shader: the full-screen quad, passing each pixel's UV in [0, 1] |
| `shaders/raytracer.frag` | **The ray tracer** (our implementation) |
| `NOTES.md` | Step-by-step notes: derivations and decisions |
