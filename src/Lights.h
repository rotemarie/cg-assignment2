#pragma once

#include <Ray.h>

/* What a light source contributes at a given surface point */
struct LightSample
{
    bool lit = false;       // false if the point is outside the spotlight cone
    vec3 toLight;           // L: normalized direction from the point towards the light
    float distance;         // distance to the light (infinity for directional lights)
};

/* Base class for all light sources */
class Light
{
public:
    vec3 intensity = vec3(0.0f);  // I_i

    virtual ~Light() = default;

    virtual LightSample sample(const vec3& point) const = 0;
};

/* Light at infinity (like the sun): only a direction */
class DirectionalLight : public Light
{
public:
    vec3 direction;  // normalized direction the light travels in

    explicit DirectionalLight(const vec3& dir) : direction(glm::normalize(dir)) {}

    LightSample sample(const vec3& point) const override;
};

/* Point light that only illuminates inside a cone around its direction */
class SpotLight : public Light
{
public:
    vec3 position;
    vec3 direction;   // normalized direction the spotlight points in
    float cosCutoff;  // cosine of the cutoff angle

    SpotLight(const vec3& dir) : position(0.0f), direction(glm::normalize(dir)), cosCutoff(1.0f) {}

    LightSample sample(const vec3& point) const override;
};
