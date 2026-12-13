#pragma once

#include <glm/glm.hpp>

using glm::vec3;

/* Small offset used to move ray origins off a surface, avoiding self-intersection ("shadow acne") */
constexpr float EPSILON = 1e-4f;

/* Recursion limit for reflective / transparent rays */
constexpr int MAX_DEPTH = 5;

/* Specular coefficient K_S, the same for all objects */
constexpr float SPECULAR_COEF = 0.7f;

/* Refractive indices */
constexpr float AIR_INDEX = 1.0f;
constexpr float GLASS_INDEX = 1.5f;

struct Ray
{
    vec3 origin;
    vec3 direction;  // always normalized, so t is the actual distance along the ray

    Ray(const vec3& o, const vec3& d) : origin(o), direction(glm::normalize(d)) {}

    vec3 at(float t) const { return origin + t * direction; }
};

class Object;

/* Information about the closest intersection of a ray with the scene */
struct HitInfo
{
    bool hit = false;
    float t = 0.0f;
    vec3 point = vec3(0.0f);
    vec3 normal = vec3(0.0f);  // outward surface normal (normalized)
    const Object* object = nullptr;
};
