#include <RayTracer.h>

#include <algorithm>
#include <cmath>

/* ---------------- Camera ---------------- */

RayTracer::RayTracer(const Scene& scene, bool phase1) : m_Scene(scene)
{
    if (phase1)
    {
        // Phase 1: the screen is the square from (-1, -1, 0) to (1, 1, 0)
        m_ScreenCenter = vec3(0.0f);
        m_Right = vec3(1.0f, 0.0f, 0.0f);
        m_Up = vec3(0.0f, 1.0f, 0.0f);
        m_ScreenWidth = 2.0f;
        m_ScreenHeight = 2.0f;
    }
    else
    {
        // Phase 2: build an orthonormal camera basis from V_to and V_up.
        // right is perpendicular to forward and up (PDF p.8); up is then recomputed
        // so all three are exactly perpendicular even if the file's V_up isn't.
        vec3 forward = glm::normalize(scene.forward);
        m_Right = glm::normalize(glm::cross(forward, scene.up));
        m_Up = glm::cross(m_Right, forward);  // already unit length: right and forward are perpendicular unit vectors

        // The screen is perpendicular to forward, screenDistance in front of the eye
        m_ScreenCenter = scene.eye + scene.screenDistance * forward;
        m_ScreenWidth = scene.screenWidth;
        m_ScreenHeight = scene.screenHeight;
    }
}

Ray RayTracer::primaryRay(int i, int j, int width, int height) const
{
    float pixelWidth = m_ScreenWidth / width;
    float pixelHeight = m_ScreenHeight / height;

    // Position of the pixel center on the screen, measured from the screen center.
    // +0.5 aims at the pixel's center instead of its top-left corner; without it
    // the image would be shifted half a pixel and never reach the right/bottom edge.
    // y starts at the top (+h/2) and goes down, since image rows are counted from the top.
    float x = -m_ScreenWidth / 2.0f + (i + 0.5f) * pixelWidth;
    float y =  m_ScreenHeight / 2.0f - (j + 0.5f) * pixelHeight;

    vec3 pixelCenter = m_ScreenCenter + x * m_Right + y * m_Up;

    return Ray(m_Scene.eye, pixelCenter - m_Scene.eye);
}

/* ---------------- Tracing ---------------- */

HitInfo RayTracer::findClosestHit(const Ray& ray, float tMin) const
{
    HitInfo closest;
    for (const auto& object : m_Scene.objects)
    {
        float t = object->intersect(ray, tMin);
        if (t > 0.0f && (!closest.hit || t < closest.t))
        {
            closest.hit = true;
            closest.t = t;
            closest.object = object.get();
        }
    }

    // Compute the point and normal only once, for the winning object
    if (closest.hit)
    {
        closest.point = ray.at(closest.t);
        closest.normal = closest.object->normalAt(closest.point);
    }
    return closest;
}

bool RayTracer::isShadowed(const Ray& shadowRay, float maxDistance) const
{
    for (const auto& object : m_Scene.objects)
    {
        // Every object blocks light, including mirror and glass ones
        float t = object->intersect(shadowRay, EPSILON);
        if (t > 0.0f && t < maxDistance)
        {
            return true;  // one blocker is enough, no need to find the closest
        }
    }
    return false;
}

/* ---------------- Phong lighting ---------------- */

// I = K_A*I_A + sum_i [ K_D*(N.L_i) + K_S*(V.R_i)^n ] * S_i * I_i
vec3 RayTracer::phong(const Ray& ray, const HitInfo& hit) const
{
    const Material& material = hit.object->material;

    // K_A = K_D = the material color (with the checkerboard pattern on planes)
    vec3 baseColor = hit.object->colorAt(hit.point);

    // Flip the normal to face the incoming ray: if N.D > 0 the ray hit the back side.
    vec3 N = hit.normal;
    if (glm::dot(N, ray.direction) > 0.0f)
    {
        N = -N;
    }

    // V: from the hit point back towards the eye
    vec3 V = -ray.direction;

    // Ambient
    vec3 color = baseColor * m_Scene.ambient;

    for (const auto& light : m_Scene.lights)
    {
        LightSample sample = light->sample(hit.point);
        if (!sample.lit)
        {
            continue;  // outside the spotlight cone
        }

        vec3 L = sample.toLight;
        float NdotL = glm::dot(N, L);
        if (NdotL <= 0.0f)
        {
            continue;  // light is behind the surface: no diffuse and no specular
        }

        // Shadow term S_i: is any object between the point and the light?
        // The ray starts slightly off the surface (on the side facing the viewer) to avoid hitting
        // the surface itself. For a spotlight only objects closer than the light count, so objects
        // behind the spotlight don't block it; for a directional light the distance is infinite.
        Ray shadowRay(hit.point + EPSILON * N, L);
        if (isShadowed(shadowRay, sample.distance))
        {
            continue;  // S_i = 0: no diffuse and no specular from this light
        }

        // Diffuse: K_D * (N.L)
        vec3 diffuse = baseColor * NdotL;

        // Specular: K_S * (V.R)^n, where R is L mirrored around N
        vec3 R = glm::reflect(-L, N);  // = 2(N.L)N - L
        float VdotR = std::max(glm::dot(V, R), 0.0f);
        vec3 specular = vec3(SPECULAR_COEF) * std::pow(VdotR, material.shininess);

        color += (diffuse + specular) * light->intensity;
    }

    return color;
}

/* ---------------- Tracing ---------------- */

vec3 RayTracer::trace(const Ray& ray, int depth) const
{
    HitInfo hit = findClosestHit(ray, 0.0f);
    if (!hit.hit)
    {
        return vec3(0.0f);  // background is black
    }

    const Material& material = hit.object->material;

    if (material.type == MaterialType::Reflective)
    {
        // Mirror: ignore the material (no Phong); the color is what the reflected ray sees.
        // In the Phong formula this is I = K_R * I_R with I_R = (1, 1, 1).
        // Recursion limit: trace() may be called at most MAX_DEPTH times in a chain, counting the
        // camera ray as the first (depth 0). So a mirror hit at depth MAX_DEPTH - 1 can't reflect
        // further, which allows MAX_DEPTH - 1 = 4 reflections (this matches the reference images).
        if (depth + 1 >= MAX_DEPTH)
        {
            return vec3(0.0f);
        }

        // Normal facing the incoming ray (the same flip as in phong)
        vec3 N = hit.normal;
        if (glm::dot(N, ray.direction) > 0.0f)
        {
            N = -N;
        }

        // R = D - 2(D.N)N: the ray mirrored around the normal
        vec3 R = glm::reflect(ray.direction, N);

        // Start slightly off the surface so the reflected ray doesn't hit the mirror itself
        Ray reflectedRay(hit.point + EPSILON * N, R);
        return trace(reflectedRay, depth + 1);
    }

    const Sphere* glassSphere = dynamic_cast<const Sphere*>(hit.object);
    if (material.type == MaterialType::Transparent && glassSphere)
    {
        // Glass sphere: ignore the material (no Phong); the color is what the refracted ray sees.
        if (depth + 1 >= MAX_DEPTH)
        {
            return vec3(0.0f);  // same recursion limit as mirrors
        }

        // 1) Entering: air -> glass. The camera is outside, so the outward normal faces the ray.
        //    Snell: n1 sin(theta1) = n2 sin(theta2); glm::refract takes eta = n1 / n2.
        vec3 N = hit.normal;
        vec3 T1 = glm::refract(ray.direction, N, AIR_INDEX / GLASS_INDEX);

        // 2) Inside: start just below the surface and find where the ray leaves the sphere.
        //    Always take the FARTHER intersection (PDF tip): the near one can be a tiny
        //    positive t at the entry point caused by rounding.
        Ray inside(hit.point - EPSILON * N, T1);
        float tExit = glassSphere->intersectFar(inside);
        if (tExit < 0.0f)
        {
            return vec3(0.0f);  // shouldn't happen for a ray that started inside
        }
        vec3 exitPoint = inside.at(tExit);
        vec3 N2 = glassSphere->normalAt(exitPoint);  // outward normal at the exit

        // 3) Leaving: glass -> air. The normal must face the ray, which is inside, so use -N2.
        vec3 T2 = glm::refract(inside.direction, -N2, GLASS_INDEX / AIR_INDEX);
        if (glm::dot(T2, T2) == 0.0f)
        {
            // Total internal reflection: refract() returns a zero vector.
            // Can't happen for a ray that entered a sphere from outside (the exit angle equals
            // the entry angle), so this is only a safety net.
            return vec3(0.0f);
        }

        // 4) Continue outside the sphere. The recursion count goes up once, after the ray
        //    leaves the sphere (PDF p.4).
        Ray outgoing(exitPoint + EPSILON * N2, T2);
        return trace(outgoing, depth + 1);
    }

    // Normal objects (and transparent planes, which the assignment doesn't require): Phong
    return phong(ray, hit);
}

/* ---------------- Render loop ---------------- */

std::vector<unsigned char> RayTracer::render(int width, int height) const
{
    std::vector<unsigned char> image(width * height * 3);

    for (int j = 0; j < height; j++)      // rows, top to bottom
    {
        for (int i = 0; i < width; i++)   // columns, left to right
        {
            vec3 color = trace(primaryRay(i, j, width, height), 0);

            // Clamp each channel to [0, 1] before converting to a byte
            color = glm::clamp(color, 0.0f, 1.0f);

            // Convert to a byte by truncating (rounding down), which matches the reference images exactly
            int index = (j * width + i) * 3;
            image[index + 0] = static_cast<unsigned char>(color.r * 255.0f);
            image[index + 1] = static_cast<unsigned char>(color.g * 255.0f);
            image[index + 2] = static_cast<unsigned char>(color.b * 255.0f);
        }
    }

    return image;
}
