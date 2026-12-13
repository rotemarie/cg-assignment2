#version 300 es
precision highp float;
precision highp int;

struct Camera {
    vec3 pos;
    vec3 forward;
    vec3 right;
    vec3 up;
};

struct Plane {
    vec3 point;
    vec3 normal;
    vec3 color;
};

struct Sphere {
    vec3 center;
    float radius;
    vec3 color;
    int type; // 0: opaque, 1: reflective, 2: refractive
};

struct Light {
    vec3 position;
    vec3 direction;
    vec3 color;
    float shininess;
    float cutoff; // if > 0.0 then spotlight else directional light
};

struct HitInfo {
    bool hit;       // false if the ray hit nothing (then only rayOrigin / rayDir are valid)
    vec3 rayOrigin;
    vec3 rayDir;
    float t;
    vec3 baseColor;
    int inside; // 1 if inside the sphere, 0 otherwise
    vec3 hitPoint;
    vec3 normal;
    int type; // 0: diffuse, 1: reflective
    int sphereIndex; // index into uSpheres of the hit sphere, -1 for the plane / no hit
};

const int TYPE_DIFFUSE = 0;
const int TYPE_REFLECTIVE = 1;
const int TYPE_REFRACTIVE = 2;

const int MAX_SPHERES = 16;
const int MAX_LIGHTS = 4;
const int MAX_DEPTH = 5;

const float EPSILON = 1e-4;              // ignore hits closer than this (self-intersection)
const float INF = 1e30;
const vec3 SKY_COLOR = vec3(0.05, 0.08, 0.2); // dark blue: color of rays that hit nothing
const vec3 AMBIENT = vec3(0.1);               // global ambient intensity (no uniform in the starter)
const float K_S = 0.7;                        // specular coefficient (same as Part 1)
const float AIR_INDEX = 1.0;                  // refractive indices (assignment: air 1, glass 1.5)
const float GLASS_INDEX = 1.5;

in vec2 vUV;
out vec4 FragColor;

uniform float uTime;
uniform ivec2 uResolution; // width and height of canvas


uniform Camera cam;
uniform Sphere uSpheres[MAX_SPHERES];
uniform int uNumSpheres;

uniform Light uLights[MAX_LIGHTS];
uniform int uNumLights;

uniform Plane uPlane;

vec3 checkerboardColor(vec3 rgbColor, vec3 hitPoint) {
    // Checkerboard pattern
    float scaleParameter = 2.0;
    float checkerboard = 0.0;
    if (hitPoint.x < 0.0) {
    checkerboard += floor((0.5 - hitPoint.x) / scaleParameter);
    }
    else {
    checkerboard += floor(hitPoint.x / scaleParameter);
    }
    if (hitPoint.z < 0.0) {
    checkerboard += floor((0.5 - hitPoint.z) / scaleParameter);
    }
    else {
    checkerboard += floor(hitPoint.z / scaleParameter);
    }
    checkerboard = (checkerboard * 0.5) - float(int(checkerboard * 0.5));
    checkerboard *= 2.0;
    if (checkerboard > 0.5) {
    return 0.5 * rgbColor;
    }
    return rgbColor;
}

/* Ray-sphere intersection (same math as Part 1).
 * With oc = O - C and b = oc.D (D is unit length):  t = -b +- sqrt(disc).
 * disc = r^2 - |oc - b*D|^2 is the "robust" form of b^2 - (|oc|^2 - r^2): it avoids the
 * cancellation that caused shadow acne in Part 1.
 * Returns the nearest t > EPSILON (or -1.0 on a miss); sets inside = true if that t is the far root,
 * i.e. the ray starts inside the sphere. */
float intersectSphere(Sphere s, vec3 ro, vec3 rd, out bool inside) {
    inside = false;
    vec3 oc = ro - s.center;
    float b = dot(oc, rd);
    vec3 h = oc - b * rd;
    float disc = s.radius * s.radius - dot(h, h);
    if (disc < 0.0) return -1.0;
    float sq = sqrt(disc);
    float t = -b - sq;           // near root
    if (t > EPSILON) return t;
    t = -b + sq;                 // far root: we are inside the sphere
    if (t > EPSILON) { inside = true; return t; }
    return -1.0;
}

/* Far root of the ray-sphere quadratic (the exit point when the ray is inside the sphere).
 * Assignment tip: inside the sphere take the further intersection, since the near one may be a
 * tiny positive t from numerical error. Returns -1.0 on a miss. */
float sphereFar(Sphere s, vec3 ro, vec3 rd) {
    vec3 oc = ro - s.center;
    float b = dot(oc, rd);
    vec3 h = oc - b * rd;
    float disc = s.radius * s.radius - dot(h, h);
    if (disc < 0.0) return -1.0;
    return -b + sqrt(disc);
}

/* Ray-plane intersection, plane given as a point P0 and normal N:
 * (O + tD - P0).N = 0  =>  t = (P0 - O).N / (D.N).  Parallel ray (D.N ~ 0) -> miss. */
float intersectPlane(Plane p, vec3 ro, vec3 rd) {
    float denom = dot(rd, p.normal);
    if (abs(denom) < 1e-6) return -1.0;
    float t = dot(p.point - ro, p.normal) / denom;
    return (t > EPSILON) ? t : -1.0;
}

/* intersects scene. gets ray origin and direction, returns hit data*/
HitInfo intersectScene(vec3 rayOrigin, vec3 rayDir) {
    HitInfo h;
    h.hit = false;
    h.rayOrigin = rayOrigin;
    h.rayDir = rayDir;
    h.t = INF;
    h.inside = 0;
    h.type = TYPE_DIFFUSE;
    h.baseColor = vec3(0.0);
    h.hitPoint = vec3(0.0);
    h.normal = vec3(0.0);
    h.sphereIndex = -1;

    int bestSphere = -1;
    bool bestInside = false;

    // GLSL ES needs a constant loop bound: loop to MAX_SPHERES and stop at the real count.
    for (int i = 0; i < MAX_SPHERES; i++) {
        if (i >= uNumSpheres) break;
        bool inside;
        float t = intersectSphere(uSpheres[i], rayOrigin, rayDir, inside);
        if (t > 0.0 && t < h.t) {
            h.t = t;
            bestSphere = i;
            bestInside = inside;
        }
    }

    float tp = intersectPlane(uPlane, rayOrigin, rayDir);
    bool planeWins = tp > 0.0 && tp < h.t;

    if (planeWins) {
        h.hit = true;
        h.t = tp;
        h.hitPoint = rayOrigin + tp * rayDir;
        h.normal = normalize(uPlane.normal);
        h.baseColor = checkerboardColor(uPlane.color, h.hitPoint);
        h.type = TYPE_DIFFUSE;
    } else if (bestSphere >= 0) {
        // Uniform arrays can be indexed by a non-constant int in GLSL ES 3.00.
        Sphere s = uSpheres[bestSphere];
        h.hit = true;
        h.hitPoint = rayOrigin + h.t * rayDir;
        h.normal = normalize(h.hitPoint - s.center);   // outward normal
        h.baseColor = s.color;
        h.type = s.type;
        h.inside = bestInside ? 1 : 0;
        h.sphereIndex = bestSphere;
    }

    // Make the normal face the incoming ray (as in Part 1): needed for lighting from inside
    // a sphere or from below the plane.
    if (h.hit && dot(h.normal, rayDir) > 0.0) h.normal = -h.normal;

    return h;
}

/* Shadow test: does anything block the segment from `origin` along L, up to maxDist?
 * Any-hit query: returns at the first blocker (no need for the closest one, no HitInfo).
 * Every object casts a shadow, including the glass sphere (same as Part 1). */
bool isShadowed(vec3 origin, vec3 L, float maxDist) {
    for (int i = 0; i < MAX_SPHERES; i++) {
        if (i >= uNumSpheres) break;
        bool inside;
        float t = intersectSphere(uSpheres[i], origin, L, inside);
        if (t > 0.0 && t < maxDist) return true;
    }
    float tp = intersectPlane(uPlane, origin, L);
    return tp > 0.0 && tp < maxDist;
}

/* Direction from point P toward light l (L), or false if P is not lit by it.
 * Directional (cutoff <= 0): L = -direction everywhere.
 * Spotlight (cutoff > 0): L = normalize(position - P); lit only inside the cone,
 * i.e. the angle between the spot direction and the ray light->P has cos >= cutoff. */
bool lightDir(Light l, vec3 P, out vec3 L) {
    if (l.cutoff <= 0.0) {
        L = -normalize(l.direction);
        return true;
    }
    L = normalize(l.position - P);
    return dot(-L, normalize(l.direction)) >= l.cutoff;
}

/* Phong lighting at a hit point:
 * I = AMBIENT*K_D + sum_lights [ K_D*(N.L) + K_S*(V.R)^n ] * I_light
 * K_D = base color (checkerboard already applied), n = light shininess. */
vec3 phong(HitInfo hit) {
    vec3 N = hit.normal;              // already faces the ray
    vec3 V = -hit.rayDir;             // toward the viewer
    vec3 kd = hit.baseColor;
    vec3 color = AMBIENT * kd;

    for (int i = 0; i < MAX_LIGHTS; i++) {
        if (i >= uNumLights) break;
        Light l = uLights[i];
        vec3 L;
        if (!lightDir(l, hit.hitPoint, L)) continue;   // outside the spotlight cone
        float NdotL = dot(N, L);
        if (NdotL <= 0.0) continue;                    // light is behind the surface
        // Shadow ray from slightly above the surface (N faces the light side since N.L > 0),
        // so the ray does not re-hit the surface it starts on (shadow acne).
        float maxDist = (l.cutoff > 0.0) ? length(l.position - hit.hitPoint) : INF;
        if (isShadowed(hit.hitPoint + EPSILON * N, L, maxDist)) continue;
        vec3 R = reflect(-L, N);                       // L mirrored around N
        float spec = pow(max(dot(V, R), 0.0), l.shininess);
        color += (kd * NdotL + K_S * spec) * l.color;
    }
    return color;
}

/* calculates color based on hit data and uv coordinates
 * Iterative version of Part 1's recursive trace(): mirrors and glass add no color of their own
 * (I_R = 1, material ignored), so the pixel color is simply what the final ray of the chain sees.
 * One loop iteration = one "recursive step"; a glass sphere (in + out) counts as one step. */
vec3 calcColor(HitInfo hit) {
    for (int depth = 0; depth < MAX_DEPTH; depth++) {
        if (!hit.hit) return SKY_COLOR;
        if (hit.type == TYPE_DIFFUSE) return clamp(phong(hit), 0.0, 1.0);

        // Recursion limit (same as Part 1): the camera ray is step 0, so at most
        // MAX_DEPTH - 1 = 4 mirror / glass steps; a path still bouncing after that is black.
        if (depth + 1 >= MAX_DEPTH) return vec3(0.0);

        vec3 D = hit.rayDir;
        vec3 N = hit.normal;           // faces the incoming ray
        vec3 ro;
        vec3 rd;

        if (hit.type == TYPE_REFLECTIVE) {
            // Mirror: R = D - 2(D.N)N, start just off the surface
            rd = reflect(D, N);
            ro = hit.hitPoint + EPSILON * N;
        } else {
            // TYPE_REFRACTIVE (spheres only). Like Part 1: refract in, jump to the far side,
            // refract out -- the whole pass through the sphere is one step.
            Sphere s = uSpheres[hit.sphereIndex];

            // Entering: air -> glass, eta = n1 / n2 = 1 / 1.5
            vec3 rdIn = refract(D, N, AIR_INDEX / GLASS_INDEX);
            vec3 pIn = hit.hitPoint - EPSILON * N;           // just inside the surface

            // Exit point: the far intersection of the inner ray with the same sphere
            float t2 = sphereFar(s, pIn, rdIn);
            vec3 P2 = pIn + t2 * rdIn;
            vec3 N2 = normalize(P2 - s.center);              // outward normal at the exit

            // Leaving: glass -> air, eta = 1.5 / 1, normal must face the incoming (inner) ray: -N2.
            // No total internal reflection is possible here: by symmetry the ray hits the exit
            // surface at the same angle it entered with.
            rd = refract(rdIn, -N2, GLASS_INDEX / AIR_INDEX);
            ro = P2 + EPSILON * N2;                          // just outside the sphere
        }

        hit = intersectScene(ro, rd);
    }
    return vec3(0.0);   // not reached (the depth check above returns first)
}

/* scales UV coordinates based on resolution
 * uv given uv are [0, 1] range
 * returns new coordinates where y range [-1, 1] and x scales according to window resolution
 */
vec2 scaleUV(vec2 uv) {
    // [0, 1] -> [-1, 1] on both axes: the screen's center becomes (0, 0)
    vec2 p = uv * 2.0 - 1.0;

    // The canvas is usually wider than tall. y stays in [-1, 1]; x is stretched by width / height
    // so one unit is the same number of pixels horizontally and vertically (no stretched image).
    float aspect = float(uResolution.x) / float(uResolution.y);
    p.x *= aspect;
    return p;
}

void main() {
    vec2 uv = scaleUV(vUV);
    vec3 rayDir = normalize(cam.forward + uv.x * cam.right + uv.y * cam.up);

    HitInfo hitInfo = intersectScene(cam.pos, rayDir);

    vec3 color = calcColor(hitInfo);
    FragColor = vec4(color, 1.0);
}

