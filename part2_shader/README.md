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

## Files
| File | Role |
|---|---|
| `index.html` | The page: a canvas and the scripts |
| `main.js` | Defines the scene (spheres, plane, lights), sends it to the shader as uniforms, draws a full-screen quad each frame |
| `camera.js`, `light.js`, `sphere.js`, `plane.js` | The scene's JavaScript classes |
| `shaders/quad.vert` | Vertex shader: the full-screen quad, passing each pixel's UV in [0, 1] |
| `shaders/raytracer.frag` | **The ray tracer** (our implementation) |
| `NOTES.md` | Step-by-step notes: derivations and decisions |
